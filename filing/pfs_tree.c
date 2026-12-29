/* The blocks of an object. If it has more than one, there are blocks of pointers to them, and
   perhaps pointers to those: PFS_FAN in each.

   fs->levels has one block of pointers for each level: the way to the last that was used. While an
   object is being changed, they are only written when another is needed in their place. So a long
   file writes each block of pointers once. */
#include "pfs_private.h"

/* How many blocks of data one block at a level leads to. */
static uint32_t reach(uint32_t level)
{
    uint32_t blocks = 1;

    for (; level != 0; level--) {
        blocks *= PFS_FAN;
    }
    return blocks;
}

uint32_t pfs_tree_count(uint32_t blocks, uint32_t level)
{
    return blocks == 0 ? 0 : ((blocks - 1) / reach(level)) + 1;
}

/* Where the pointer to a block of pointers is: in the level above, or in the object. */
static struct pfs_pointer *place_of(struct pfs *fs, struct pfs_object *object, uint32_t level,
                                    uint32_t number)
{
    return level >= object->depth || level >= PFS_LEVELS
               ? &object->root
               : &fs->levels[level + 1].block.pointers[number % PFS_FAN];
}

/* ---- Writing ---- */

/* Writes one block of pointers in a new place, and says so in what leads to it. */
static result_t save(struct pfs *fs, uint32_t level)
{
    struct pfs_level *is = &fs->levels[level];
    struct pfs_object *object = fs->changing;
    struct pfs_pointer new;

    if (!is->is_changed) {
        return 0;
    }
    is->block.header.id = object->id;
    is->block.header.level = level;
    is->block.header.number = is->number;
    result_t result = pfs_write_block(fs, &new, &is->block.header, PFS_POINTERS);
    if (result >= 0) {
        result = pfs_map_release(fs, is->from.block);
    }
    if (result < 0) {
        return result;
    }
    is->from = new;
    is->is_changed = false;
    *place_of(fs, object, level, is->number) = new;
    if (level < object->depth && level < PFS_LEVELS) {
        fs->levels[level + 1].is_changed = true;
    }
    return 0;
}

result_t pfs_tree_finish(struct pfs *fs)
{
    result_t result = 0;

    for (uint32_t level = 1; level <= PFS_LEVELS && result >= 0; level++) {
        result = save(fs, level);
    }
    fs->changing = 0;
    return result;
}

/* Writes the levels up to one, as that is about to have another block. */
static result_t save_below(struct pfs *fs, uint32_t last)
{
    result_t result = 0;

    for (uint32_t level = 1; level <= last && result >= 0; level++) {
        result = save(fs, level);
    }
    return result;
}

/* ---- Reading ---- */

/* Is the block that a level has the one that is wanted? One that has been changed isn't on the disc
   yet, and is known by its number. */
static bool has_block(const struct pfs *fs, const struct pfs_object *object, uint32_t level,
                      uint32_t number, const struct pfs_pointer *from)
{
    const struct pfs_level *is = &fs->levels[level];

    if (is->is_changed) {
        return fs->changing == object && is->number == number;
    }
    return is->is_loaded && is->number == number && is->block.header.id == object->id &&
           from->block != 0 && is->from.block == from->block && is->from.sum == from->sum;
}

/* Sees that a level has some block of pointers. The level above it must have the right one. */
static result_t load(struct pfs *fs, struct pfs_object *object, uint32_t level, uint32_t number)
{
    const struct pfs_pointer *from = place_of(fs, object, level, number);
    struct pfs_level *is = &fs->levels[level];

    if (has_block(fs, object, level, number, from)) {
        return 0;
    }
    const result_t result = save_below(fs, level);
    if (result < 0) {
        return result;
    }
    is->is_loaded = false;
    is->from = *from;
    is->number = number;
    if (from->block == 0 && !fs->salvage) {
        bytes_clear((uint8_t *)&is->block, sizeof is->block);
    } else {
        const struct pfs_header wanted = {
            .kind = PFS_POINTERS,
            .id = object->id,
            .level = level,
            .number = number,
        };
        const result_t read = pfs_read_block(fs, &is->from, &wanted, &is->block);

        if (read < 0) {
            return read;
        }
    }
    is->block.header.id = object->id;
    is->is_loaded = true;
    return 0;
}

/* Sees that every level down to one has what leads to a block of data. */
static result_t load_way(struct pfs *fs, struct pfs_object *object, uint32_t last, uint32_t number)
{
    result_t result = object->depth > PFS_LEVELS ? -FILING_BROKEN_DIRECTORY : 0;

    for (uint32_t level = object->depth; level >= last && level != 0 && result >= 0; level--) {
        result = load(fs, object, level, number / reach(level));
    }
    return result;
}

result_t pfs_tree_get(struct pfs *fs, struct pfs_object *object, uint32_t level, uint32_t number,
                      struct pfs_pointer *pointer)
{
    const result_t result = load_way(fs, object, level + 1, number * reach(level));

    if (result >= 0) {
        *pointer = *place_of(fs, object, level, number);
    }
    return result;
}

/* ---- Changing ---- */

/* Puts a new level on top. What there was is the first thing that it leads to. */
static result_t add_level(struct pfs *fs, struct pfs_object *object)
{
    const struct pfs_pointer none = {0};
    const result_t result = save_below(fs, object->depth);

    if (result < 0) {
        return result;
    }
    if (object->depth == PFS_LEVELS) {
        return -FILING_DISC_FULL;
    }
    object->depth++;
    struct pfs_level *top = &fs->levels[object->depth];
    bytes_clear((uint8_t *)&top->block, sizeof top->block);
    top->block.header.id = object->id;
    top->block.pointers[0] = object->root;
    top->from = none;
    top->number = 0;
    top->is_loaded = true;
    top->is_changed = true;
    object->root = none;
    return 0;
}

result_t pfs_tree_set(struct pfs *fs, struct pfs_object *object, uint32_t number,
                      const struct pfs_pointer *pointer)
{
    result_t result = 0;

    if (fs->changing != object) {
        result = pfs_tree_finish(fs);
        fs->changing = object;
    }
    while (result >= 0 && object->depth < PFS_LEVELS + 1 && number >= reach(object->depth)) {
        result = add_level(fs, object);
    }
    if (result >= 0) {
        result = load_way(fs, object, 1, number);
    }
    if (result < 0) {
        return result;
    }
    *place_of(fs, object, 0, number) = *pointer;
    if (object->depth != 0) {
        fs->levels[1].is_changed = true;
    }
    return 0;
}

/* ---- Cutting ---- */

/* Gives back the blocks at one level that aren't needed any more. */
static result_t cut_level(struct pfs *fs, struct pfs_object *object, uint32_t level,
                          uint32_t old_blocks, uint32_t blocks)
{
    const struct pfs_pointer none = {0};
    const uint32_t end = pfs_tree_count(old_blocks, level);

    for (uint32_t number = pfs_tree_count(blocks, level); number < end; number++) {
        struct pfs_pointer pointer;
        result_t result = pfs_tree_get(fs, object, level, number, &pointer);

        if (result >= 0) {
            result = pfs_map_release(fs, pointer.block);
        }
        if (result < 0) {
            return result;
        }
        *place_of(fs, object, level, number) = none;
        /* What led to it stays if it also leads to something that is needed. */
        if (level < object->depth && number / PFS_FAN < pfs_tree_count(blocks, level + 1)) {
            fs->levels[level + 1].is_changed = true;
        }
    }
    return 0;
}

result_t pfs_tree_cut(struct pfs *fs, struct pfs_object *object, uint32_t old_blocks,
                      uint32_t blocks)
{
    if (object->depth > PFS_LEVELS) {
        return -FILING_BROKEN_DIRECTORY;
    }
    result_t result = fs->changing == object ? 0 : pfs_tree_finish(fs);

    fs->changing = object;
    for (uint32_t level = 0; level <= object->depth && result >= 0; level++) {
        result = cut_level(fs, object, level, old_blocks, blocks);
    }
    if (result >= 0) {
        result = pfs_tree_finish(fs);
    }
    /* A level that leads to only one thing isn't needed. */
    while (result >= 0 && object->depth != 0 && blocks <= reach(object->depth - 1)) {
        struct pfs_pointer below = {0};

        if (blocks != 0) {
            result = pfs_tree_get(fs, object, object->depth - 1, 0, &below);
        }
        if (result >= 0) {
            result = pfs_map_release(fs, object->root.block);
        }
        object->root = below;
        object->depth--;
    }
    return result;
}
