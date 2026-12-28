/* The discs of a box. This takes the place of decompile/system/discs.c, as the discs here are also
   those of the other boxes.

   A filing system remembers parts of its disc, such as the map of free space. If another box has
   changed the disc, that is out of date. So each thing that Panos does with files goes through a
   procedure here, which takes the kernel's lock, and has the filing system start again if there
   has been a change. The filing systems find a file by its name each time, so nothing else can be
   out of date.

   A box doesn't know which files another has open. So it can delete one that another is reading,
   and then the other gets an error. */
#include "../../decompile/disc/adfs.h"
#include "../../decompile/disc/blocks.h"
#include "../../decompile/disc/fat.h"
#include "../../decompile/disc/file_disc.h"
#include "../../decompile/disc/filing_device.h"
#include "../../decompile/system/system.h"
#include "../shared/ask.h"

struct disc {
    struct volume shared; /* first: what Panos has, whose procedures take the lock */
    struct volume *own;   /* one of the two below, or null if there is no disc of a known kind */
    struct block_device *device;
    const char *kind;
    struct adfs adfs;
    struct fat fat;
};

static struct disc discs[MOST_DISCS];

/* ---- Blocks ---- */

struct drive {
    struct blocks blocks; /* first, so that a pointer to one is a pointer to the other */
    uint32_t number;
};

static uint32_t smaller(uint32_t a, uint32_t b)
{
    return a < b ? a : b;
}

static bool transfer(const struct blocks *blocks, enum call call, uint32_t block, uint32_t count,
                     uint32_t place)
{
    const struct drive *drive = (const struct drive *)blocks;

    while (count != 0) {
        const uint32_t some = smaller(count, DISC_MOST_BLOCKS);

        if (ask(call, drive->number, block, some, place) != 1) {
            return false;
        }
        block += some;
        place += some * BLOCK_SIZE;
        count -= some;
    }
    return true;
}

static bool read_blocks(struct blocks *blocks, uint32_t block, uint32_t count, uint8_t *to)
{
    return transfer(blocks, CALL_DISC_READ, block, count, address_of(to));
}

static bool write_blocks(struct blocks *blocks, uint32_t block, uint32_t count, const uint8_t *from)
{
    return transfer(blocks, CALL_DISC_WRITE, block, count, address_of(from));
}

struct block_device *hardware_find_disc(uint32_t number)
{
    static struct drive drives[HARDWARE_MOST_DISCS];
    struct drive *drive = &drives[number];
    const int32_t size = ask(CALL_DISC_SIZE, number, 0, 0, 0);

    if (size <= 0) {
        return 0;
    }
    drive->number = number;
    drive->blocks.read = read_blocks;
    drive->blocks.write = write_blocks;
    blocks_start(&drive->blocks, (uint32_t)size);
    return &drive->blocks.device;
}

/* ---- The lock ---- */

static int32_t changes_known; /* how often the discs had changed when this last had the lock */

/* Has a filing system forget what it knows of its disc. */
static void start_again(struct disc *disc)
{
    const uint32_t kept = disc->fat.kept_cluster;

    if (disc->own == &disc->adfs.volume) {
        (void)adfs_open(&disc->adfs, disc->device);
    } else if (disc->own == &disc->fat.volume) {
        (void)fat_open(&disc->fat, disc->device);
        disc->fat.kept_cluster = kept;
    }
}

static void lock(void)
{
    int32_t changes = ask(CALL_DISC_LOCK, 0, 0, 0, 0);

    while (changes == LATER) {
        hardware_wait();
        changes = ask(CALL_DISC_LOCK, 0, 0, 0, 0);
    }
    if (changes != changes_known) {
        for (uint32_t i = 0; i < MOST_DISCS; i++) {
            start_again(&discs[i]);
        }
    }
}

static result_t unlock(bool changed, result_t result)
{
    changes_known = ask(CALL_DISC_UNLOCK, changed, 0, 0, 0);
    return result;
}

/* ---- The procedures of a volume, with the lock ---- */

/* The filing system that does the work. */
static struct volume *own(struct volume *volume)
{
    return ((struct disc *)volume)->own;
}

static result_t find(struct volume *volume, const char *path, struct file *file)
{
    lock();
    return unlock(false, own(volume)->system->find(own(volume), path, file));
}

static result_t list(struct volume *volume, const char *path, uint32_t index, struct file *file)
{
    lock();
    return unlock(false, own(volume)->system->list(own(volume), path, index, file));
}

static result_t read(struct volume *volume, const char *path, uint32_t from, uint32_t length,
                     void *to)
{
    lock();
    return unlock(false, own(volume)->system->read(own(volume), path, from, length, to));
}

static result_t save(struct volume *volume, const char *path, const struct file *file,
                     const void *data)
{
    lock();
    return unlock(true, own(volume)->system->save(own(volume), path, file, data));
}

static result_t write(struct volume *volume, const char *path, uint32_t from, uint32_t length,
                      const void *data)
{
    lock();
    return unlock(true, own(volume)->system->write(own(volume), path, from, length, data));
}

static result_t set(struct volume *volume, const char *path, const struct file *file)
{
    lock();
    return unlock(true, own(volume)->system->set(own(volume), path, file));
}

static result_t remove(struct volume *volume, const char *path)
{
    lock();
    return unlock(true, own(volume)->system->remove(own(volume), path));
}

static result_t rename(struct volume *volume, const char *from, const char *to)
{
    lock();
    return unlock(true, own(volume)->system->rename(own(volume), from, to));
}

static result_t make_directory(struct volume *volume, const char *path)
{
    lock();
    return unlock(true, own(volume)->system->make_directory(own(volume), path));
}

static const struct filing_system with_lock = {
    .find = find,
    .list = list,
    .read = read,
    .save = save,
    .write = write,
    .set = set,
    .remove = remove,
    .rename = rename,
    .make_directory = make_directory,
};

/* ---- Finding the discs ---- */

/* Works out which kind of disc this is, and gives it to Panos. */
static void open_disc(struct disc *disc, struct block_device *device)
{
    disc->shared.system = &with_lock;
    disc->device = device;
    if (adfs_open(&disc->adfs, device) >= 0) {
        disc->kind = "ADFS";
        disc->own = &disc->adfs.volume;
        filing_device_add_adfs(&disc->shared);
    } else if (fat_open(&disc->fat, device) >= 0) {
        disc->kind = fat_kind(&disc->fat);
        disc->own = &disc->fat.volume;
        filing_device_add_host(&disc->shared);
    }
}

/* The first FAT disc can have an ADFS disc as a file. */
static void open_file_disc(struct disc *disc)
{
    static struct file_disc file;

    for (uint32_t i = 0; i < HARDWARE_MOST_DISCS; i++) {
        if (discs[i].own == &discs[i].fat.volume) {
            if (file_disc_open(&file, &discs[i].fat, "$.panos/dat") >= 0) {
                open_disc(disc, &file.device);
            }
            return;
        }
    }
}

/* Finds the discs. IO must have been started. */
void discs_start(void)
{
    lock();
    for (uint32_t i = 0; i < HARDWARE_MOST_DISCS; i++) {
        struct block_device *device = hardware_find_disc(i);

        if (device) {
            open_disc(&discs[i], device);
        }
    }
    open_file_disc(&discs[HARDWARE_MOST_DISCS]);
    (void)unlock(false, 0);
    (void)filing_device_start(); /* if it fails there are no files, and File says so */
}

/* Returns the kind of a disc, or null if it isn't there. */
const char *discs_kind(int number)
{
    return discs[number].kind;
}
