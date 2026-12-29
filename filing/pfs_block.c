/* Reading and writing blocks, with their checksums. */
#include "pfs_private.h"

/* CRC-32, as in Ethernet and zip files. The table is made when it is first wanted. */
static const uint32_t *sum_table(void)
{
    enum {
        VALUES = 256,
        BITS = 8,
    };

    static uint32_t table[VALUES];

    for (uint32_t i = 1; i < VALUES && table[VALUES - 1] == 0; i++) {
        uint32_t sum = i;

        for (uint32_t bit = 0; bit < BITS; bit++) {
            sum = sum >> 1 ^ ((sum & 1) != 0 ? 0xEDB88320u : 0);
        }
        /* The last is the one that says that the table is there. */
        table[i] = sum;
    }
    return table;
}

static uint32_t sum_words(uint32_t sum, const uint32_t *words, uint32_t count)
{
    const uint32_t *table = sum_table();

    for (uint32_t i = 0; i < count; i++) {
        sum ^= words[i];
        for (uint32_t byte = 0; byte < sizeof sum; byte++) {
            sum = sum >> 8 ^ table[sum & 0xFF];
        }
    }
    return sum;
}

/* The sum of a file's block. It must be on a multiple of 4, or the processor must not mind. */
uint32_t pfs_sum(const void *data)
{
    const uint8_t *bytes = data;
    const uint32_t *table = sum_table();
    uint32_t sum = UINT32_MAX;

    if ((uintptr_t)data % sizeof(uint32_t) == 0) {
        return ~sum_words(sum, data, PFS_BLOCK_WORDS);
    }
    for (uint32_t i = 0; i < PFS_BLOCK_SIZE; i++) {
        sum = sum >> 8 ^ table[(sum ^ bytes[i]) & 0xFF];
    }
    return ~sum;
}

/* The sum of a block with a header, without the word that has the sum. */
static uint32_t sum_sealed(const struct pfs_header *header)
{
    const uint32_t *words = (const uint32_t *)header;
    const uint32_t before = (sizeof *header / sizeof *words) - 1;

    return ~sum_words(sum_words(UINT32_MAX, words, before), words + before + 1,
                      PFS_BLOCK_WORDS - before - 1);
}

void pfs_seal(const struct pfs *fs, struct pfs_header *header, enum pfs_kind kind)
{
    header->magic = PFS_MAGIC;
    header->kind = kind;
    header->generation = fs->work.header.generation;
    header->sum = sum_sealed(header);
}

bool pfs_is_good(const struct pfs_header *header, enum pfs_kind kind)
{
    return header->magic == PFS_MAGIC && header->kind == (uint32_t)kind &&
           header->sum == sum_sealed(header);
}

/* ---- Reading ---- */

/* Is this block a part of the disc that files can have? */
static bool is_for_files(const struct pfs *fs, uint32_t block)
{
    return block >= pfs_map_end(&fs->work) && block < fs->work.block_count;
}

static bool is_wanted(const struct pfs_header *header, const struct pfs_header *wanted)
{
    return pfs_is_good(header, (enum pfs_kind)wanted->kind) && header->id == wanted->id &&
           header->level == wanted->level && header->number == wanted->number;
}

result_t pfs_read_block(struct pfs *fs, struct pfs_pointer *from, const struct pfs_header *wanted,
                        void *to)
{
    const struct pfs_header *header = to;
    const struct pfs_pointer none = {0};

    if (is_for_files(fs, from->block) && fs->device->read(fs->device, from->block, to) &&
        is_wanted(header, wanted) && header->sum == from->sum) {
        return 0;
    }
    if (!fs->salvage) {
        return -FILING_BROKEN_DIRECTORY;
    }
    fs->damage++;
    *from = none;
    if (!fs->salvage(fs, wanted, to)) {
        bytes_clear(to, PFS_BLOCK_SIZE);
    }
    return 0;
}

result_t pfs_read_data(struct pfs *fs, const struct pfs_pointer *from, void *to)
{
    if (from->block == 0) {
        bytes_clear(to, PFS_BLOCK_SIZE);
        return 0;
    }
    return is_for_files(fs, from->block) && fs->device->read(fs->device, from->block, to) &&
                   pfs_sum(to) == from->sum
               ? 0
               : -FILING_DISC_ERROR;
}

/* ---- Writing ---- */

result_t pfs_write_data(struct pfs *fs, struct pfs_pointer *to, const void *data)
{
    const result_t result = pfs_map_allocate(fs, &to->block);

    if (result < 0) {
        return result;
    }
    to->sum = pfs_sum(data);
    return fs->device->write(fs->device, to->block, data, false) ? 0 : -FILING_DISC_ERROR;
}

result_t pfs_write_block(struct pfs *fs, struct pfs_pointer *to, struct pfs_header *header,
                         enum pfs_kind kind)
{
    const result_t result = pfs_map_allocate(fs, &to->block);

    if (result < 0) {
        return result;
    }
    pfs_seal(fs, header, kind);
    to->sum = header->sum;
    return fs->device->write(fs->device, to->block, header, false) ? 0 : -FILING_DISC_ERROR;
}
