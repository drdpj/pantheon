/* Where a disc of Pantheon's own kind is: a whole drive, a part of one, or a file on a FAT disc.
   Its blocks are pages, which the kernel keeps in memory for all the boxes. */
#include "../../decompile/disc/blocks.h"
#include "../shared/ask.h"
#include "discs.h"

enum {
    BLOCKS_IN_PAGE = PFS_BLOCK_SIZE / BLOCK_SIZE,
    SECTORS_IN_PAGE = PFS_BLOCK_SIZE / SECTOR_SIZE,
};

/* ---- The device ---- */

/* Where a page is on the drive. pfs_place_in_file has seen that each is in one piece. */
static uint32_t find(const struct pfs_place *place, uint32_t page)
{
    uint32_t sector = page * SECTORS_IN_PAGE;

    if (!place->file) {
        return place->start + (page * BLOCKS_IN_PAGE);
    }
    uint32_t i = 0;
    while (sector >= place->file->pieces[i].count) {
        sector -= place->file->pieces[i].count;
        i++;
    }
    return (place->file->pieces[i].sector + sector) / SECTORS_IN_BLOCK;
}

static bool do_call(struct pfs_device *device, enum call call, uint32_t page, uint32_t memory,
                    bool is_summary)
{
    const struct pfs_place *place = (const struct pfs_place *)device;

    return page < device->block_count &&
           ask(call, place->drive, find(place, page), memory, is_summary) == 1;
}

static bool read(struct pfs_device *device, uint32_t page, void *to)
{
    return do_call(device, CALL_CACHE_READ, page, address_of(to), false);
}

static bool write(struct pfs_device *device, uint32_t page, const void *from, bool is_summary)
{
    return do_call(device, CALL_CACHE_WRITE, page, address_of(from), is_summary);
}

static bool is_written(struct pfs_device *device, uint32_t page)
{
    return do_call(device, CALL_CACHE_IS_WRITTEN, page, 0, false);
}

static void forget(struct pfs_device *device, uint32_t page)
{
    (void)do_call(device, CALL_CACHE_FORGET, page, 0, false);
}

static bool sync(struct pfs_device *device)
{
    return do_call(device, CALL_CACHE_SYNC, 0, 0, false);
}

/* ---- Finding it ---- */

static void start(struct pfs_place *place, uint32_t drive, uint32_t first, uint32_t page_count)
{
    const struct pfs_place new = {
        .device = {page_count, read, write, is_written, forget, sync},
        .drive = drive,
        .start = first,
    };

    *place = new;
}

void pfs_place_whole(struct pfs_place *place, uint32_t drive, const struct block_device *device)
{
    start(place, drive, 0, device->sector_count / SECTORS_IN_PAGE);
}

/* The first block of a drive can say how it is divided. The number for a part that nobody has given
   a meaning is 16_7F, so that is Pantheon's. */
bool pfs_place_in_part(struct pfs_place *place, uint32_t drive, struct block_device *device)
{
    enum {
        FIRST_PART = 446,
        PART_SIZE = 16,
        PARTS = 4,
        PART_KIND = 4,
        PART_START = 8,
        PART_COUNT = 12,
        KIND_PANTHEON = 0x7F,
        END_MARK = 0xAA55,
    };

    uint8_t first[BLOCK_SIZE];

    if (!device->read(device, 0, SECTORS_IN_BLOCK, first) ||
        bytes_get(first + BLOCK_SIZE - 2, 2) != END_MARK) {
        return false;
    }
    for (uint32_t i = 0; i < PARTS; i++) {
        const uint8_t *part = first + FIRST_PART + (i * PART_SIZE);

        if (part[PART_KIND] == KIND_PANTHEON) {
            start(place, drive, bytes_get(part + PART_START, 4),
                  bytes_get(part + PART_COUNT, 4) / BLOCKS_IN_PAGE);
            return true;
        }
    }
    return false;
}

void pfs_place_in_file(struct pfs_place *place, uint32_t drive, const struct file_disc *file)
{
    uint32_t before = 0;
    bool is_good = true;

    for (uint32_t i = 0; i < file->piece_count; i++) {
        is_good &= before % SECTORS_IN_PAGE == 0 && file->pieces[i].sector % SECTORS_IN_BLOCK == 0;
        before += file->pieces[i].count;
    }
    start(place, drive, 0, is_good ? file->device.sector_count / SECTORS_IN_PAGE : 0);
    place->file = file;
}
