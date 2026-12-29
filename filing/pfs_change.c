/* Opening a disc, and making changes to it. A change is made in "work", and in free blocks. Then a
   summary is written, and it becomes "now".

   If the device hasn't written the last summary yet, the new one takes its place there. "other" is
   then still the one on the disc, and none of its blocks have been touched. */
#include "pfs_private.h"

void pfs_cancel(struct pfs *fs)
{
    fs->work = fs->now;
    fs->work.header.generation = fs->now.header.generation + 1;
    fs->map.number = PFS_NONE;
    fs->map.is_changed = false;
    fs->changing = 0;
    fs->forgotten_count = 0;
    for (uint32_t i = 0; i <= PFS_LEVELS; i++) {
        fs->levels[i].is_loaded = false;
        fs->levels[i].is_changed = false;
    }
}

result_t pfs_commit(struct pfs *fs)
{
    const result_t result = pfs_map_save(fs);

    if (result < 0) {
        return result;
    }
    const bool is_written = fs->device->is_written(fs->device, PFS_SUMMARIES + fs->place);
    const uint32_t place = is_written ? 1 - fs->place : fs->place;

    pfs_seal(fs, &fs->work.header, PFS_SUMMARY);
    if (!fs->device->write(fs->device, PFS_SUMMARIES + place, &fs->work, true)) {
        return -FILING_DISC_ERROR;
    }
    if (is_written) {
        fs->other = fs->now;
    }
    fs->now = fs->work;
    fs->place = place;
    for (uint32_t i = 0; i < fs->forgotten_count; i++) {
        fs->device->forget(fs->device, fs->forgotten[i]);
    }
    fs->forgotten_count = 0;
    fs->map.number = PFS_NONE;
    fs->work.header.generation++;
    return 0;
}

result_t pfs_end(struct pfs *fs, result_t result)
{
    if (result >= 0) {
        const result_t committed = pfs_commit(fs);

        result = committed < 0 ? committed : result;
    }
    if (result < 0) {
        pfs_cancel(fs);
    }
    return result;
}

/* Has the summary before the last forget its blocks, by making two that are the same. */
result_t pfs_settle(struct pfs *fs)
{
    return fs->device->sync(fs->device) ? pfs_end(fs, 0) : -FILING_DISC_ERROR;
}

result_t pfs_change(struct pfs *fs, pfs_change_t make, const void *arguments, bool may_use_last)
{
    fs->may_use_last = may_use_last;
    result_t result = pfs_end(fs, make(fs, arguments));

    if (result == -FILING_DISC_FULL) {
        result = pfs_settle(fs);
        if (result >= 0) {
            result = pfs_end(fs, make(fs, arguments));
        }
    }
    return result;
}

/* ---- Opening ---- */

/* Is this summary whole, and does it describe this disc? */
static bool read_summary(struct pfs_device *device, uint32_t place, struct pfs_summary *to)
{
    return device->block_count >= PFS_LEAST_BLOCKS &&
           device->read(device, PFS_SUMMARIES + place, to) &&
           pfs_is_good(&to->header, PFS_SUMMARY) && to->version == PFS_VERSION &&
           to->block_count <= device->block_count && to->map_count <= PFS_MOST_MAPS;
}

result_t pfs_open(struct pfs *fs, struct pfs_device *device)
{
    const bool is_first_good = read_summary(device, 0, &fs->now);
    const bool is_second_good = read_summary(device, 1, &fs->other);

    fs->volume.system = &pfs_system;
    fs->device = device;
    fs->salvage = 0;
    fs->leaf_from.block = 0;
    fs->place = 0;
    if (!is_first_good && !is_second_good) {
        return -FILING_BAD_MAP;
    }
    if (!is_first_good ||
        (is_second_good && fs->other.header.generation > fs->now.header.generation)) {
        fs->work = fs->now;
        fs->now = fs->other;
        fs->other = is_first_good ? fs->work : fs->now;
        fs->place = 1;
    } else if (!is_second_good) {
        fs->other = fs->now;
    }
    pfs_cancel(fs);
    return 0;
}
