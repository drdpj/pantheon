/* The discs of a box. This takes the place of decompile/system/discs.c, as the discs here are also
   those of the other boxes.

   A filing system remembers parts of its disc, such as the map of free space. If another box has
   changed the disc, that is out of date. So each thing that Panos does with files goes through a
   procedure here, which takes the kernel's lock, and has the filing system start again if there
   has been a change. The filing systems find a file by its name each time, so nothing else can be
   out of date.

   Pantheon's own filing system has a disc to itself, or a part of one, or a file on a FAT disc.

   The kernel knows which files each box has open. The others can read those, but not change them.
 */
#include "../../decompile/disc/adfs.h"
#include "../../decompile/disc/blocks.h"
#include "../../decompile/disc/fat.h"
#include "../../decompile/disc/file_disc.h"
#include "../../decompile/disc/filing_device.h"
#include "../../decompile/system/system.h"
#include "../shared/ask.h"
#include "disc_private.h"

struct disc discs[MOST_DISCS];

/* ---- The lock ---- */

static int32_t changes_known; /* how often the discs had changed when this last had the lock */

/* Uses a disc of Pantheon's own kind, if this is one. */
static bool open_pfs(struct disc *disc)
{
    if (disc->place.device.block_count == 0 || pfs_open(&disc->pfs, &disc->place.device) < 0) {
        return false;
    }
    disc->shared.system = &discs_with_lock;
    disc->kind = "PFS";
    disc->own = &disc->pfs.volume;
    return true;
}

/* Has a filing system forget what it knows of its disc. A disc that had none may have been
   formatted. */
static void start_again(struct disc *disc)
{
    uint32_t kept[FAT_MOST_KEPT];

    if (disc->own == &disc->adfs.volume) {
        (void)adfs_open(&disc->adfs, disc->device);
    } else if (disc->own == &disc->fat.volume) {
        for (uint32_t i = 0; i < FAT_MOST_KEPT; i++) {
            kept[i] = disc->fat.kept_clusters[i];
        }
        (void)fat_open(&disc->fat, disc->device);
        for (uint32_t i = 0; i < FAT_MOST_KEPT; i++) {
            disc->fat.kept_clusters[i] = kept[i];
        }
    } else if (disc->own) {
        (void)pfs_open(&disc->pfs, disc->pfs.device);
    } else if (open_pfs(disc)) {
        filing_device_add_own(&disc->shared);
    }
}

void discs_lock(void)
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

result_t discs_unlock(bool changed, result_t result)
{
    changes_known = ask(CALL_DISC_UNLOCK, changed, 0, 0, 0);
    return result;
}

/* ---- Finding the discs ---- */

/* Works out which kind of disc this is, and gives it to Panos. */
static void open_disc(struct disc *disc, struct block_device *device)
{
    disc->shared.system = &discs_with_lock;
    disc->device = device;
    if (adfs_open(&disc->adfs, device) >= 0) {
        disc->kind = "ADFS";
        disc->own = &disc->adfs.volume;
        filing_device_add_adfs(&disc->shared);
    } else if (open_pfs(disc)) {
        filing_device_add_own(&disc->shared);
    } else if (fat_open(&disc->fat, device) >= 0) {
        disc->kind = fat_kind(&disc->fat);
        disc->own = &disc->fat.volume;
        filing_device_add_host(&disc->shared);
    }
}

/* The first FAT disc can have others as files. */
static void open_files(void)
{
    static struct file_disc adfs_file;
    static struct file_disc pfs_file;
    uint32_t number = 0;

    while (number < HARDWARE_MOST_DISCS && discs[number].own != &discs[number].fat.volume) {
        number++;
    }
    if (number == HARDWARE_MOST_DISCS || discs[number].own == 0) {
        return;
    }
    if (file_disc_open(&adfs_file, &discs[number].fat, "$.panos/dat") >= 0) {
        open_disc(&discs[ADFS_FILE], &adfs_file.device);
    }
    if (file_disc_open(&pfs_file, &discs[number].fat, "$.pantheon/pfs") >= 0) {
        pfs_place_in_file(&discs[PFS_FILE].place, number, &pfs_file);
        if (open_pfs(&discs[PFS_FILE])) {
            filing_device_add_own(&discs[PFS_FILE].shared);
        }
    }
}

/* A disc that is divided can have a part for Pantheon. */
static void open_part(uint32_t number, struct block_device *device)
{
    struct disc *disc = &discs[PFS_PART];

    if (!disc->own && pfs_place_in_part(&disc->place, number, device) && open_pfs(disc)) {
        filing_device_add_own(&disc->shared);
    }
}

/* Taking the lock is enough, as that looks at every disc if another box has changed any. */
static void look_again(void)
{
    discs_lock();
    (void)discs_unlock(false, 0);
}

/* Finds the discs. IO must have been started. */
void discs_start(void)
{
    filing_device_name_own("pfs", look_again);
    discs_lock();
    for (uint32_t i = 0; i < HARDWARE_MOST_DISCS; i++) {
        struct block_device *device = hardware_find_disc(i);

        if (device) {
            pfs_place_whole(&discs[i].place, i, device);
            open_disc(&discs[i], device);
            open_part(i, device);
        }
    }
    open_files();
    (void)discs_unlock(false, 0);
    (void)filing_device_start(); /* if it fails there are no files, and File says so */
}

/* Returns the kind of a disc, or null if it isn't there. */
const char *discs_kind(int number)
{
    return discs[number].kind;
}

/* ---- For pfs_commands.c ---- */

bool discs_is_in_use(uint32_t number)
{
    return disc_ask_about(CALL_FILE_CAN_CHANGE, &discs[number].shared, "$", true) != 1;
}

struct pfs_device *discs_pfs_device(uint32_t number)
{
    struct disc *disc = number < MOST_DISCS ? &discs[number] : 0;
    const bool is_other = disc && disc->own && disc->own != &disc->pfs.volume;

    return disc && !is_other && disc->place.device.block_count != 0 ? &disc->place.device : 0;
}

uint32_t discs_size(uint32_t number)
{
    const struct disc *disc = &discs[number];

    if (disc->device) {
        return disc->device->sector_count / SECTORS_IN_BLOCK;
    }
    return disc->place.device.block_count * (PFS_BLOCK_SIZE / BLOCK_SIZE);
}

result_t discs_work(uint32_t number, discs_work_t work, void *argument)
{
    struct disc *disc = &discs[number];

    discs_lock();
    const result_t result = work(&disc->pfs, &disc->place.device, argument);
    disc->pfs.volume.system = &pfs_system;
    start_again(disc);
    return discs_unlock(true, result);
}
