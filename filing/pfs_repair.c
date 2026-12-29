/* The repair. When a block can't be read, it looks through the whole disc for another copy. There
   often is one, as a change never writes over what was there. If not, a part of a file is lost, and
   has zeros in its place, or some names are lost from a directory.

   The map isn't trusted: it is made again from what is found. That has to come before anything is
   changed, so that nothing which can still be found is written over. */
#include "pfs_visit.h"

static struct pfs_visit visit;

/* ---- The map ---- */

static result_t mark_entry(struct pfs_visit *is, struct pfs_entry *entry)
{
    return pfs_visit_blocks(is, entry);
}

/* Makes the map from the blocks that are found to be in use. */
static result_t make_map(struct pfs *fs)
{
    const uint32_t parts = visit.check->marks_words / PFS_MAP_WORDS;
    result_t result = parts != 0 ? 0 : PANOS_ERROR(FACILITY_STORE, STORE_FULL);

    fs->work.free_count = 0;
    for (uint32_t part = 0; part < fs->work.map_count && result >= 0; part += parts) {
        visit.first_block = part * PFS_MAP_BITS;
        bytes_clear((uint8_t *)visit.check->marks, visit.check->marks_words * 4);
        result = pfs_visit_all(&visit, mark_entry);
        for (uint32_t i = 0; i < parts && part + i < fs->work.map_count && result >= 0; i++) {
            result = pfs_write_map(fs, part + i, visit.check->marks + (i * PFS_MAP_WORDS));
        }
    }
    result = pfs_end(fs, result);
    return result < 0 ? result : pfs_settle(fs);
}

/* ---- Files ---- */

/* Does something else have this block too? */
static bool is_shared(uint32_t block)
{
    for (uint32_t i = 0; i < visit.shared_count && i < PFS_MOST_SHARED; i++) {
        if (visit.shared[i] == block) {
            return true;
        }
    }
    return visit.shared_count > PFS_MOST_SHARED;
}

/* Works out what a file's new pointer should be. A block that can't be read becomes none, which is
   zeros, and so does one that needs a copy if the disc is full. */
static result_t choose_block(struct pfs *fs, struct pfs_pointer *pointer)
{
    const struct pfs_pointer none = {0};

    if (pointer->block == 0) {
        return 0;
    }
    if (pfs_read_data(fs, pointer, fs->data) < 0) {
        *pointer = none;
        return 0;
    }
    if (!is_shared(pointer->block)) {
        return 0;
    }
    const result_t result = pfs_write_data(fs, pointer, fs->data);
    if (result == -FILING_DISC_FULL) {
        *pointer = none;
        return 0;
    }
    return result;
}

/* Makes a file's pointers again, with all of its blocks that can be read. */
static result_t rebuild_file(struct pfs *fs, struct pfs_object *object)
{
    static struct pfs_pointer pointers[PFS_FAN];
    struct pfs_object new = {.id = object->id, .length = object->length};
    const uint32_t blocks = pfs_file_blocks(object->length);
    result_t result = 0;

    for (uint32_t first = 0; first < blocks && result >= 0; first += PFS_FAN) {
        const uint32_t count = blocks - first < PFS_FAN ? blocks - first : (uint32_t)PFS_FAN;

        for (uint32_t i = 0; i < count && result >= 0; i++) {
            result = pfs_tree_get(fs, object, 0, first + i, &pointers[i]);
        }
        fs->salvage = 0; /* the new pointers aren't anywhere yet */
        for (uint32_t i = 0; i < count && result >= 0; i++) {
            result = choose_block(fs, &pointers[i]);
            if (result >= 0) {
                result = pfs_tree_set(fs, &new, first + i, &pointers[i]);
            }
        }
        if (result >= 0) {
            result = pfs_tree_finish(fs);
        }
        fs->salvage = pfs_salvage;
    }
    *object = new;
    return result;
}

/* ---- Directories ---- */

static bool is_entry_good(const struct pfs_entry *entry)
{
    return entry->name[0] != 0 && entry->name[PFS_NAME_SIZE - 1] == 0 &&
           entry->object.depth <= PFS_LEVELS && entry->object.id != 0;
}

/* Puts in a directory those of a block's entries that it hasn't got. */
static result_t add_entries(struct pfs *fs, struct pfs_object *directory,
                            const struct pfs_leaf *leaf)
{
    result_t result = 0;

    for (uint32_t i = 0; i < leaf->header.count && i < PFS_ENTRIES && result >= 0; i++) {
        struct pfs_entry other;
        uint32_t index;

        if (!is_entry_good(&leaf->entries[i])) {
            continue;
        }
        result = pfs_directory_find(fs, directory, leaf->entries[i].name, &index, &other);
        if (result == 0) {
            result = pfs_directory_insert(fs, directory, index, &leaf->entries[i]);
        }
    }
    return result;
}

/* Makes a directory again from every block of it that can be found. */
static result_t rebuild_directory(struct pfs *fs, struct pfs_object *object)
{
    static struct pfs_leaf leaf;
    struct pfs_object new = {.id = object->id};
    result_t result = 0;

    for (uint32_t i = 0; i < pfs_directory_blocks(object->length) && result >= 0; i++) {
        result = pfs_directory_read_leaf(fs, object, i);
        leaf = fs->leaf;
        fs->salvage = 0;
        if (result >= 0) {
            result = add_entries(fs, &new, &leaf);
        }
        fs->salvage = pfs_salvage;
    }
    *object = new;
    return result;
}

/* ---- Everything ---- */

/* Are the names of a directory in order? */
static bool is_in_order(struct pfs *fs, struct pfs_object *directory)
{
    struct pfs_entry last = {.name = ""};
    struct pfs_entry entry;

    for (uint32_t i = 0; i < directory->length; i++) {
        if (pfs_directory_get(fs, directory, i, &entry) < 0 || !is_entry_good(&entry) ||
            pfs_compare_names(last.name, entry.name) >= 0) {
            return false;
        }
        last = entry;
    }
    return true;
}

/* Puts a file or directory right, if there is anything wrong with it. That is a whole change. */
static result_t repair_entry(struct pfs_visit *is, struct pfs_entry *entry)
{
    struct pfs *fs = is->fs;
    struct pfs_walk *walk = &is->walk;

    fs->damage = 0;
    result_t result = pfs_visit_blocks(is, entry);
    if (result < 0 ||
        (fs->damage == 0 && (entry->is_directory == 0 || is_in_order(fs, &entry->object)))) {
        return result;
    }
    if (entry->is_directory != 0) {
        result = rebuild_directory(fs, &entry->object);
    } else {
        result = rebuild_file(fs, &entry->object);
    }
    if (result >= 0 && walk->count == 0) {
        fs->work.root = entry->object;
    } else if (result >= 0) {
        result = pfs_directory_replace(fs, &walk->steps[walk->count - 1].directory,
                                       walk->steps[walk->count - 1].index, entry);
        if (result >= 0) {
            result = pfs_update(fs, walk);
        }
    }
    result = pfs_end(fs, result);
    if (result >= 0) {
        pfs_visit_say(is, "was repaired, and may have lost something");
    }
    return result;
}

/* Two files can seem to have the same block, if one of them is an old copy. So this has marks too,
   and the second file gets a copy of the block. */
static result_t repair_all(struct pfs *fs)
{
    const uint32_t some = visit.check->marks_words * 32;
    result_t result = 0;

    for (uint32_t first = 0; first < fs->work.block_count && result >= 0; first += some) {
        visit.first_block = first;
        bytes_clear((uint8_t *)visit.check->marks, visit.check->marks_words * 4);
        result = pfs_visit_all(&visit, repair_entry);
        if (some >= fs->work.block_count - first) {
            break;
        }
    }
    return result;
}

result_t pfs_repair(struct pfs *fs, struct pfs_device *device, struct pfs_check *check)
{
    result_t result = pfs_open(fs, device);

    check->problems = 0;
    visit.fs = fs;
    visit.check = check;
    visit.is_quiet = false;
    if (result < 0) {
        result = pfs_salvage_summary(fs, device);
        check->problems++;
        if (result >= 0 && check->say) {
            check->say(check, "", "there was no summary, so it was made again");
        }
    }
    pfs_salvage_start(fs, &visit);
    fs->salvage = pfs_salvage;
    fs->may_use_last = true;
    if (result >= 0) {
        result = make_map(fs);
    }
    /* What a repair no longer needs isn't free until the map is made again. So if the disc is full,
       this goes on after that, for as long as it gets further. */
    uint32_t done = 0;
    while (result >= 0) {
        result = repair_all(fs);
        if (result != -FILING_DISC_FULL || check->problems == done) {
            break;
        }
        done = check->problems;
        result = make_map(fs);
    }
    fs->salvage = 0;
    if (result >= 0) {
        result = make_map(fs);
    }
    return result;
}
