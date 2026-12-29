/* Directories. The entries are in the order of their names, with no gaps, in blocks of PFS_ENTRIES.
   So the place of any entry is known from its number, and a name is found by halving. */
#include "pfs_private.h"

uint32_t pfs_directory_blocks(uint32_t entries)
{
    return (entries + PFS_ENTRIES - 1) / PFS_ENTRIES;
}

/* Compares names without minding capitals. Returns less than 0, 0, or more, as strcmp does. */
int pfs_compare_names(const char *a, const char *b)
{
    uint32_t i = 0;

    while (i < PFS_NAME_SIZE - 1 && a[i] != 0 && bytes_capital(a[i]) == bytes_capital(b[i])) {
        i++;
    }
    return (int)(uint8_t)bytes_capital(a[i]) - (int)(uint8_t)bytes_capital(b[i]);
}

/* ---- Blocks ---- */

/* Gets a block of a directory into fs->leaf. */
result_t pfs_directory_read_leaf(struct pfs *fs, struct pfs_object *directory, uint32_t number)
{
    const struct pfs_header wanted = {.kind = PFS_LEAF, .id = directory->id, .number = number};
    struct pfs_pointer from;
    result_t result = pfs_tree_get(fs, directory, 0, number, &from);

    if (result < 0 || (from.block != 0 && from.block == fs->leaf_from.block &&
                       from.sum == fs->leaf_from.sum && fs->leaf.header.id == directory->id)) {
        return result;
    }
    fs->leaf_from.block = 0;
    result = pfs_read_block(fs, &from, &wanted, &fs->leaf);
    if (result >= 0) {
        fs->leaf_from = from;
    }
    return result;
}

/* Writes fs->leaf in a new place. "old" is where it was, or none. */
static result_t write_leaf(struct pfs *fs, struct pfs_object *directory, uint32_t number,
                           uint32_t count)
{
    const uint32_t old = fs->leaf_from.block;
    struct pfs_pointer new;

    fs->leaf.header.id = directory->id;
    fs->leaf.header.level = 0;
    fs->leaf.header.number = number;
    fs->leaf.header.count = count;
    fs->leaf_from.block = 0;
    result_t result = pfs_write_block(fs, &new, &fs->leaf.header, PFS_LEAF);
    if (result >= 0) {
        result = pfs_map_release(fs, old);
    }
    if (result >= 0) {
        result = pfs_tree_set(fs, directory, number, &new);
    }
    if (result >= 0) {
        fs->leaf_from = new;
    }
    return result;
}

/* How many entries a block has, if the directory has some number of them. */
static uint32_t count_in(uint32_t entries, uint32_t number)
{
    const uint32_t before = number * PFS_ENTRIES;

    return entries - before < PFS_ENTRIES ? entries - before : (uint32_t)PFS_ENTRIES;
}

/* ---- Finding ---- */

result_t pfs_directory_get(struct pfs *fs, struct pfs_object *directory, uint32_t index,
                           struct pfs_entry *entry)
{
    const result_t result = pfs_directory_read_leaf(fs, directory, index / PFS_ENTRIES);

    if (result >= 0) {
        *entry = fs->leaf.entries[index % PFS_ENTRIES];
    }
    return result;
}

result_t pfs_directory_find(struct pfs *fs, struct pfs_object *directory, const char *name,
                            uint32_t *index, struct pfs_entry *entry)
{
    uint32_t first = 0;
    uint32_t end = directory->length;

    while (first < end) {
        const uint32_t middle = first + ((end - first) / 2);
        const result_t result = pfs_directory_get(fs, directory, middle, entry);

        if (result < 0) {
            return result;
        }
        const int order = pfs_compare_names(name, entry->name);
        if (order == 0) {
            *index = middle;
            return 1;
        }
        if (order < 0) {
            end = middle;
        } else {
            first = middle + 1;
        }
    }
    *index = first;
    return 0;
}

/* ---- Changing ---- */

result_t pfs_directory_replace(struct pfs *fs, struct pfs_object *directory, uint32_t index,
                               const struct pfs_entry *entry)
{
    const uint32_t number = index / PFS_ENTRIES;
    result_t result = pfs_directory_read_leaf(fs, directory, number);

    if (result >= 0) {
        fs->leaf.entries[index % PFS_ENTRIES] = *entry;
        result = write_leaf(fs, directory, number, count_in(directory->length, number));
    }
    return result < 0 ? result : pfs_tree_finish(fs);
}

/* Every entry after the new one moves up. The last of each block goes to the next. */
result_t pfs_directory_insert(struct pfs *fs, struct pfs_object *directory, uint32_t index,
                              const struct pfs_entry *entry)
{
    struct pfs_entry *entries = fs->leaf.entries;
    struct pfs_entry carried = *entry;
    uint32_t place = index % PFS_ENTRIES;
    const uint32_t old_blocks = pfs_directory_blocks(directory->length);
    result_t result = 0;

    directory->length++;
    const uint32_t blocks = pfs_directory_blocks(directory->length);
    for (uint32_t number = index / PFS_ENTRIES; number < blocks && result >= 0; number++) {
        const uint32_t count = count_in(directory->length, number);

        if (number < old_blocks) {
            result = pfs_directory_read_leaf(fs, directory, number);
        } else {
            fs->leaf_from.block = 0;
            bytes_clear((uint8_t *)&fs->leaf, sizeof fs->leaf);
        }
        if (result < 0) {
            break;
        }
        const struct pfs_entry last = entries[PFS_ENTRIES - 1];
        for (uint32_t i = count - 1; i > place; i--) {
            entries[i] = entries[i - 1];
        }
        entries[place] = carried;
        carried = last;
        place = 0;
        result = write_leaf(fs, directory, number, count);
    }
    return result < 0 ? result : pfs_tree_finish(fs);
}

/* Every entry after it moves down. This goes from the last block to the first. */
result_t pfs_directory_remove(struct pfs *fs, struct pfs_object *directory, uint32_t index)
{
    struct pfs_entry *entries = fs->leaf.entries;
    struct pfs_entry carried = {.name = ""};
    const uint32_t first = index / PFS_ENTRIES;
    const uint32_t old_blocks = pfs_directory_blocks(directory->length);
    const uint32_t blocks = pfs_directory_blocks(directory->length - 1);
    result_t result = 0;

    directory->length--;
    for (uint32_t number = old_blocks; number > first && result >= 0; number--) {
        const uint32_t place = number - 1 == first ? index % PFS_ENTRIES : 0;

        result = pfs_directory_read_leaf(fs, directory, number - 1);
        if (result < 0) {
            break;
        }
        const struct pfs_entry removed = entries[place];
        for (uint32_t i = place; i < PFS_ENTRIES - 1; i++) {
            entries[i] = entries[i + 1];
        }
        entries[PFS_ENTRIES - 1] = carried;
        carried = removed;
        if (number <= blocks) {
            result = write_leaf(fs, directory, number - 1, count_in(directory->length, number - 1));
        } else {
            fs->leaf_from.block = 0; /* it is empty now, and is cut off below */
        }
    }
    if (result >= 0) {
        result = pfs_tree_finish(fs);
    }
    return result < 0 || blocks == old_blocks ? result
                                              : pfs_tree_cut(fs, directory, old_blocks, blocks);
}
