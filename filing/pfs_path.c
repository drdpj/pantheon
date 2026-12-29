/* Finding files by their paths, such as "$.Library.Set". */
#include "pfs_private.h"

/* Gets the next part of a path as a name. Returns the rest of the path, or null if the part isn't
   a good name. */
static const char *take_name(const char *path, char *name)
{
    uint32_t length = 0;

    bytes_clear((uint8_t *)name, PFS_NAME_SIZE);
    for (; path[length] != 0 && path[length] != '.'; length++) {
        if (length == PFS_NAME_SIZE - 1 || (uint8_t)path[length] < ' ' || path[length] == ':' ||
            path[length] == '*' || path[length] == '#' || path[length] == '"') {
            return 0;
        }
        name[length] = path[length];
    }
    return length != 0 && !(length == 1 && name[0] == '$') ? path + length : 0;
}

/* Goes into the directory that the walk has found. */
static result_t go_in(struct pfs_walk *walk)
{
    if (!walk->is_found || walk->entry.is_directory == 0) {
        return -FILING_NOT_FOUND;
    }
    if (walk->count == PFS_DEEPEST) {
        return -FILING_BAD_NAME;
    }
    walk->steps[walk->count].directory = walk->entry.object;
    walk->steps[walk->count].index = 0;
    walk->count++;
    return 0;
}

result_t pfs_walk(struct pfs *fs, const char *path, struct pfs_walk *walk)
{
    const struct pfs_entry root = {.name = "$", .is_directory = 1, .object = fs->work.root};

    walk->count = 0;
    walk->is_found = true;
    walk->is_root = path[0] == '$' && path[1] == 0;
    walk->entry = root;
    if (path[0] != '$' || (path[1] != 0 && path[1] != '.')) {
        return -FILING_BAD_NAME;
    }
    path++;
    while (*path == '.') {
        char name[PFS_NAME_SIZE];
        result_t result = go_in(walk);

        if (result < 0) {
            return result;
        }
        path = take_name(path + 1, name);
        if (!path) {
            return -FILING_BAD_NAME;
        }
        result = pfs_directory_find(fs, &walk->steps[walk->count - 1].directory, name,
                                    &walk->steps[walk->count - 1].index, &walk->entry);
        if (result < 0) {
            return result;
        }
        walk->is_found = result != 0;
        if (!walk->is_found) {
            const struct pfs_entry none = {.name = ""};

            walk->entry = none;
            bytes_copy((uint8_t *)walk->entry.name, (const uint8_t *)name, sizeof name);
        }
    }
    return 0;
}

result_t pfs_find(struct pfs *fs, const char *path, struct pfs_walk *walk)
{
    const result_t result = pfs_walk(fs, path, walk);

    if (result < 0) {
        return result;
    }
    return walk->is_found ? 0 : -FILING_NOT_FOUND;
}

result_t pfs_update(struct pfs *fs, struct pfs_walk *walk)
{
    for (uint32_t i = walk->count - 1; i > 0; i--) {
        struct pfs_object *outside = &walk->steps[i - 1].directory;
        const uint32_t index = walk->steps[i - 1].index;
        struct pfs_entry entry;
        result_t result = pfs_directory_get(fs, outside, index, &entry);

        if (result >= 0) {
            entry.object = walk->steps[i].directory;
            result = pfs_directory_replace(fs, outside, index, &entry);
        }
        if (result < 0) {
            return result;
        }
    }
    fs->work.root = walk->steps[0].directory;
    return 0;
}
