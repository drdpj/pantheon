/* Going through everything on a disc. pfs_visit.h describes this. */
#include "pfs_visit.h"

/* ---- Saying what is wrong ---- */

/* Adds a name to a path, if there is room. */
static uint32_t add_name(char *path, uint32_t length, const char *name)
{
    if (length != 0 && length < PFS_PATH_SIZE - 1) {
        path[length] = '.';
        length++;
    }
    for (uint32_t i = 0; i < PFS_NAME_SIZE && name[i] != 0 && length < PFS_PATH_SIZE - 1; i++) {
        path[length] = name[i];
        length++;
    }
    path[length] = 0;
    return length;
}

/* The names of the directories on the way are read again. That doesn't matter, as this is rare. */
void pfs_visit_say(struct pfs_visit *visit, const char *what)
{
    static char path[PFS_PATH_SIZE];
    struct pfs_walk *walk = &visit->walk;
    uint32_t length = add_name(path, 0, "$");

    visit->check->problems++;
    if (visit->is_quiet || !visit->check->say) {
        return;
    }
    for (uint32_t i = 0; i < walk->count; i++) {
        struct pfs_entry entry = {.name = "?"};

        if (i + 1 < walk->count) {
            (void)pfs_directory_get(visit->fs, &walk->steps[i].directory, walk->steps[i].index,
                                    &entry);
        } else {
            entry = walk->entry;
        }
        length = add_name(path, length, entry.name);
    }
    visit->check->say(visit->check, path, what);
}

/* ---- Blocks ---- */

bool pfs_visit_mark(const struct pfs_visit *visit, uint32_t block)
{
    const struct pfs_summary *summary = &visit->fs->work;
    const uint32_t index = block - visit->first_block;
    uint32_t *marks = visit->check->marks;

    if (block < pfs_map_end(summary) || block >= summary->block_count) {
        return false;
    }
    if (block < visit->first_block || index / 32 >= visit->check->marks_words) {
        return true; /* another time through the disc looks at this one */
    }
    if ((marks[index / 32] >> (index % 32) & 1) != 0) {
        return false;
    }
    marks[index / 32] |= 1u << (index % 32);
    return true;
}

uint32_t pfs_visit_block_count(const struct pfs_entry *entry)
{
    return entry->is_directory != 0 ? pfs_directory_blocks(entry->object.length)
                                    : pfs_file_blocks(entry->object.length);
}

/* Reads a block with data, or of a directory. */
static result_t read_last(struct pfs *fs, struct pfs_entry *entry, uint32_t number,
                          const struct pfs_pointer *pointer)
{
    if (entry->is_directory != 0) {
        return pfs_directory_read_leaf(fs, &entry->object, number);
    }
    return pfs_read_data(fs, pointer, fs->data);
}

static void note_shared(struct pfs_visit *visit, uint32_t block)
{
    if (visit->shared_count < PFS_MOST_SHARED) {
        visit->shared[visit->shared_count] = block;
    }
    visit->shared_count++;
    visit->fs->damage++;
}

/* A block that is found by the repair in another place has a pointer to nowhere. The repair marks
   that itself. */
result_t pfs_visit_blocks(struct pfs_visit *visit, struct pfs_entry *entry)
{
    struct pfs *fs = visit->fs;
    const uint32_t blocks = pfs_visit_block_count(entry);

    visit->shared_count = 0;
    for (uint32_t level = 0; level <= entry->object.depth; level++) {
        const uint32_t count = pfs_tree_count(blocks, level);

        for (uint32_t number = 0; number < count; number++) {
            struct pfs_pointer pointer;
            const result_t result = pfs_tree_get(fs, &entry->object, level, number, &pointer);

            if (result < 0) {
                return result;
            }
            if (pointer.block != 0 && !pfs_visit_mark(visit, pointer.block)) {
                note_shared(visit, pointer.block);
            }
            if (level == 0 && read_last(fs, entry, number, &pointer) < 0) {
                fs->damage++;
            }
        }
    }
    return 0;
}

/* ---- Everything ---- */

/* The repair may have found an older copy of the last block of a directory, with more entries than
   the directory has now. They are looked at too, as they may be all that is left of some files. */
static void count_entries(struct pfs *fs, struct pfs_object *directory)
{
    const uint32_t blocks = pfs_directory_blocks(directory->length);

    if (blocks != 0 && pfs_directory_read_leaf(fs, directory, blocks - 1) >= 0) {
        const uint32_t count = fs->leaf.header.count;
        const uint32_t length = ((blocks - 1) * PFS_ENTRIES) + count;

        if (count <= PFS_ENTRIES && length > directory->length) {
            directory->length = length;
        }
    }
}

/* Does what is wanted with the entry that the walk leads to, and goes in if it is a directory. */
static result_t visit_entry(struct pfs_visit *visit, pfs_visitor_t visitor)
{
    struct pfs_walk *walk = &visit->walk;
    struct pfs_entry entry = walk->entry;

    if (visit->fs->salvage && entry.is_directory != 0) {
        count_entries(visit->fs, &entry.object);
    }
    const result_t result = visitor(visit, &entry);

    if (result < 0 || entry.is_directory == 0) {
        return result;
    }
    if (walk->count == PFS_DEEPEST) {
        pfs_visit_say(visit, "is too deep, so what is in it was left out");
        return 0;
    }
    walk->steps[walk->count].directory = entry.object;
    walk->steps[walk->count].index = 0;
    walk->count++;
    return 0;
}

result_t pfs_visit_all(struct pfs_visit *visit, pfs_visitor_t visitor)
{
    struct pfs_walk *walk = &visit->walk;
    const struct pfs_entry root = {.name = "$", .is_directory = 1, .object = visit->fs->work.root};
    result_t result = 0;

    walk->count = 0;
    walk->entry = root;
    result = visit_entry(visit, visitor);
    while (result >= 0 && walk->count != 0) {
        const uint32_t last = walk->count - 1;

        if (walk->steps[last].index == walk->steps[last].directory.length) {
            walk->count--;
            if (walk->count != 0) {
                walk->steps[walk->count - 1].index++;
            }
            continue;
        }
        const uint32_t before = walk->count;
        if (pfs_directory_get(visit->fs, &walk->steps[last].directory, walk->steps[last].index,
                              &walk->entry) < 0) {
            walk->steps[last].index++; /* the directory's own visit has said so */
            continue;
        }
        result = visit_entry(visit, visitor);
        if (walk->count == before) {
            walk->steps[last].index++;
        }
    }
    return result;
}
