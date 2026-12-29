/* Which blocks are in use. The map has a bit for each, in parts that are a block long.

   Each part has three places on the disc. The newest summary uses one of them, and the summary
   before that perhaps another. So there is always one that can be written. */
#include "pfs_private.h"

enum {
    PLACE_BITS = 2,
    PLACES_IN_BYTE = 4,
    PLACE_MASK = 3,
};

uint32_t pfs_map_place(const struct pfs_summary *summary, uint32_t number)
{
    const uint32_t shift = number % PLACES_IN_BYTE * PLACE_BITS;

    return summary->places[number / PLACES_IN_BYTE] >> shift & PLACE_MASK;
}

void pfs_map_set_place(struct pfs_summary *summary, uint32_t number, uint32_t place)
{
    const uint32_t shift = number % PLACES_IN_BYTE * PLACE_BITS;
    uint8_t *byte = &summary->places[number / PLACES_IN_BYTE];

    *byte = (uint8_t)((*byte & ~(uint32_t)(PLACE_MASK << shift)) | place << shift);
}

uint32_t pfs_map_block(const struct pfs_summary *summary, uint32_t number)
{
    return PFS_MAPS + (number * PFS_MAP_PLACES) + pfs_map_place(summary, number);
}

uint32_t pfs_map_end(const struct pfs_summary *summary)
{
    return PFS_MAPS + (summary->map_count * PFS_MAP_PLACES);
}

/* ---- The part that is in memory ---- */

/* Chooses the place that neither of the two summaries uses. */
static uint32_t free_place(const struct pfs *fs, uint32_t number)
{
    uint32_t place = 0;

    while (place == pfs_map_place(&fs->now, number) || place == pfs_map_place(&fs->other, number)) {
        place++;
    }
    return place;
}

result_t pfs_map_save(struct pfs *fs)
{
    struct pfs_map_cache *map = &fs->map;

    if (!map->is_changed) {
        return 0;
    }
    if (pfs_map_place(&fs->work, map->number) == pfs_map_place(&fs->now, map->number)) {
        pfs_map_set_place(&fs->work, map->number, free_place(fs, map->number));
    }
    map->work.header.number = map->number;
    pfs_seal(fs, &map->work.header, PFS_MAP);
    map->is_changed = false;
    return fs->device->write(fs->device, pfs_map_block(&fs->work, map->number), &map->work, false)
               ? 0
               : -FILING_DISC_ERROR;
}

static bool read_part(struct pfs *fs, const struct pfs_summary *summary, uint32_t number,
                      struct pfs_map *to)
{
    return fs->device->read(fs->device, pfs_map_block(summary, number), to) &&
           pfs_is_good(&to->header, PFS_MAP) && to->header.number == number;
}

static result_t load(struct pfs *fs, uint32_t number)
{
    struct pfs_map_cache *map = &fs->map;

    if (map->number == number) {
        return 0;
    }
    const result_t result = pfs_map_save(fs);
    if (result < 0) {
        return result;
    }
    map->number = PFS_NONE;
    if (!read_part(fs, &fs->work, number, &map->work) ||
        !read_part(fs, &fs->now, number, &map->now)) {
        return -FILING_BAD_MAP;
    }
    /* The older one only matters if the newer is lost, so without it this is still right. */
    if (!read_part(fs, &fs->other, number, &map->other)) {
        map->other = map->now;
    }
    map->number = number;
    return 0;
}

/* ---- Blocks ---- */

/* Finds a free bit in the part that is in memory, from a word on. Returns PFS_NONE if there is
   none. */
static uint32_t find_free(const struct pfs_map_cache *map, uint32_t word)
{
    for (; word < PFS_MAP_WORDS; word++) {
        const uint32_t used = map->work.words[word] | map->now.words[word] | map->other.words[word];

        for (uint32_t bit = 0; used != UINT32_MAX && bit < 32; bit++) {
            if ((used >> bit & 1) == 0) {
                return (word * 32) + bit;
            }
        }
    }
    return PFS_NONE;
}

/* How many blocks are kept for changes that make room. */
static uint32_t kept_back(const struct pfs *fs)
{
    enum {
        PART = 32,
        LEAST = 4,
        MOST = 128,
    };

    const uint32_t count = fs->work.block_count / PART;

    if (fs->may_use_last || count < LEAST) {
        return fs->may_use_last ? 0 : (uint32_t)LEAST;
    }
    return count < MOST ? count : (uint32_t)MOST;
}

/* The block is wanted again after all. */
static void remember(struct pfs *fs, uint32_t block)
{
    for (uint32_t i = 0; i < fs->forgotten_count; i++) {
        if (fs->forgotten[i] == block) {
            fs->forgotten_count--;
            fs->forgotten[i] = fs->forgotten[fs->forgotten_count];
            return;
        }
    }
}

/* It looks from where the last one was found, so that what is written together is together on the
   disc, and the same blocks aren't used again and again. */
result_t pfs_map_allocate(struct pfs *fs, uint32_t *block)
{
    struct pfs_map_cache *map = &fs->map;
    uint32_t number = fs->work.next_block / PFS_MAP_BITS;
    uint32_t word = fs->work.next_block % PFS_MAP_BITS / 32;

    if (fs->work.free_count <= kept_back(fs)) {
        return -FILING_DISC_FULL;
    }
    /* The first part comes twice, as the search began in the middle of it. */
    for (uint32_t i = 0; i <= fs->work.map_count; i++) {
        const result_t result = load(fs, number);

        if (result < 0) {
            return result;
        }
        const uint32_t bit = find_free(map, word);
        if (bit != PFS_NONE) {
            map->work.words[bit / 32] |= 1u << (bit % 32);
            map->is_changed = true;
            fs->work.free_count--;
            *block = (number * PFS_MAP_BITS) + bit;
            fs->work.next_block = *block;
            remember(fs, *block);
            return 0;
        }
        number = (number + 1) % fs->work.map_count;
        word = 0;
    }
    return -FILING_DISC_FULL;
}

/* A block that has only been used since the last summary was really written needn't go to the disc
   at all. */
static void note_forgotten(struct pfs *fs, uint32_t block, uint32_t bit)
{
    if ((fs->map.other.words[bit / 32] >> (bit % 32) & 1) == 0 &&
        fs->forgotten_count < PFS_MOST_FORGOTTEN) {
        fs->forgotten[fs->forgotten_count] = block;
        fs->forgotten_count++;
    }
}

result_t pfs_map_release(struct pfs *fs, uint32_t block)
{
    const uint32_t bit = block % PFS_MAP_BITS;

    if (block == 0) {
        return 0;
    }
    const result_t result = load(fs, block / PFS_MAP_BITS);
    if (result < 0) {
        return result;
    }
    if ((fs->map.work.words[bit / 32] >> (bit % 32) & 1) == 0) {
        return -FILING_BAD_MAP;
    }
    fs->map.work.words[bit / 32] &= ~(1u << (bit % 32));
    fs->map.is_changed = true;
    fs->work.free_count++;
    note_forgotten(fs, block, bit);
    return 0;
}

result_t pfs_map_is_used(struct pfs *fs, uint32_t block, bool *is_used)
{
    const uint32_t bit = block % PFS_MAP_BITS;
    const result_t result = load(fs, block / PFS_MAP_BITS);

    *is_used = result >= 0 && (fs->map.work.words[bit / 32] >> (bit % 32) & 1) != 0;
    return result;
}
