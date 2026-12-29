/* Making an empty disc. */
#include "pfs_private.h"

result_t pfs_make_summary(struct pfs_summary *summary, uint32_t block_count)
{
    bytes_clear((uint8_t *)summary, sizeof *summary);
    if (block_count > PFS_MOST_MAPS * PFS_MAP_BITS) {
        block_count = PFS_MOST_MAPS * PFS_MAP_BITS;
    }
    summary->version = PFS_VERSION;
    summary->block_count = block_count;
    summary->map_count = ((block_count - 1) / PFS_MAP_BITS) + 1;
    summary->next_id = PFS_ROOT_ID + 1;
    summary->next_block = pfs_map_end(summary);
    summary->root.id = PFS_ROOT_ID;
    return block_count >= PFS_LEAST_BLOCKS && pfs_map_end(summary) < block_count
               ? 0
               : -FILING_DISC_FULL;
}

/* Puts in the map which blocks of one part are used. "marks" can be null. */
result_t pfs_write_map(struct pfs *fs, uint32_t number, const uint32_t *marks)
{
    struct pfs_map *map = &fs->map.work;
    const uint32_t first = number * PFS_MAP_BITS;

    bytes_clear((uint8_t *)map, sizeof *map);
    for (uint32_t i = 0; i < PFS_MAP_BITS; i++) {
        const uint32_t block = first + i;
        const bool is_ours = block < pfs_map_end(&fs->work) || block >= fs->work.block_count;
        const bool is_marked = marks && (marks[i / 32] >> (i % 32) & 1) != 0;

        if (is_ours || is_marked) {
            map->words[i / 32] |= 1u << (i % 32);
        } else {
            fs->work.free_count++;
        }
    }
    fs->map.number = number;
    fs->map.is_changed = true;
    const result_t result = pfs_map_save(fs);
    fs->map.number = PFS_NONE;
    return result;
}

/* Both summaries are written, so that nothing is left of an old one. */
result_t pfs_format(struct pfs *fs, struct pfs_device *device)
{
    result_t result = pfs_make_summary(&fs->now, device->block_count);

    fs->device = device;
    fs->volume.system = &pfs_system;
    fs->salvage = 0;
    fs->other = fs->now;
    fs->place = 0;
    pfs_cancel(fs);
    for (uint32_t i = 0; i < fs->work.map_count && result >= 0; i++) {
        result = pfs_write_map(fs, i, 0);
    }
    if (result < 0) {
        return result;
    }
    pfs_seal(fs, &fs->work.header, PFS_SUMMARY);
    if (!device->sync(device)) {
        return -FILING_DISC_ERROR;
    }
    for (uint32_t place = 0; place < 2; place++) {
        if (!device->write(device, PFS_SUMMARIES + place, &fs->work, true) ||
            !device->sync(device)) {
            return -FILING_DISC_ERROR;
        }
    }
    return pfs_open(fs, device);
}
