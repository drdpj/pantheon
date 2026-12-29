/* What a filing system must do, but for the changes: finding, listing and reading. */
#include "pfs_private.h"

uint32_t pfs_file_blocks(uint32_t length)
{
    return length == 0 ? 0 : ((length - 1) / PFS_BLOCK_SIZE) + 1;
}

/* Describes an entry as the rest of the system wants it. */
static void describe(const struct pfs_entry *entry, struct file *file)
{
    const struct file empty = {
        .load = entry->load,
        .execute = entry->execute,
        .length = entry->is_directory != 0 ? 0 : entry->object.length,
        .attributes = entry->attributes,
        .is_directory = entry->is_directory != 0,
    };

    *file = empty;
    bytes_copy((uint8_t *)file->name, (const uint8_t *)entry->name, sizeof entry->name - 1);
    bytes_copy((uint8_t *)file->short_name, (const uint8_t *)entry->name, LONGEST_SHORT_NAME);
}

static result_t find(struct volume *volume, const char *path, struct file *file)
{
    struct pfs *fs = (struct pfs *)volume;
    struct pfs_walk walk;
    const result_t result = pfs_find(fs, path, &walk);

    if (result >= 0) {
        describe(&walk.entry, file);
    }
    return result;
}

static result_t list(struct volume *volume, const char *path, uint32_t index, struct file *file)
{
    struct pfs *fs = (struct pfs *)volume;
    struct pfs_walk walk;
    struct pfs_entry entry;
    result_t result = pfs_find(fs, path, &walk);

    if (result >= 0 && walk.entry.is_directory == 0) {
        result = -FILING_NOT_FOUND;
    }
    if (result < 0 || index >= walk.entry.object.length) {
        return result;
    }
    result = pfs_directory_get(fs, &walk.entry.object, index, &entry);
    if (result < 0) {
        return result;
    }
    describe(&entry, file);
    return 1;
}

/* Reads a part of one block. A whole block goes straight to its place. */
static result_t read_part(struct pfs *fs, struct pfs_object *object, uint32_t from, uint32_t length,
                          uint8_t *to)
{
    const uint32_t start = from % PFS_BLOCK_SIZE;
    struct pfs_pointer pointer;
    result_t result = pfs_tree_get(fs, object, 0, from / PFS_BLOCK_SIZE, &pointer);

    if (result < 0) {
        return result;
    }
    if (length == PFS_BLOCK_SIZE) {
        return pfs_read_data(fs, &pointer, to);
    }
    result = pfs_read_data(fs, &pointer, fs->data);
    if (result >= 0) {
        bytes_copy(to, (const uint8_t *)fs->data + start, length);
    }
    return result;
}

static result_t read(struct volume *volume, const char *path, uint32_t from, uint32_t length,
                     void *to)
{
    struct pfs *fs = (struct pfs *)volume;
    struct pfs_walk walk;
    uint8_t *bytes = to;
    result_t result = pfs_find(fs, path, &walk);

    if (result < 0) {
        return result;
    }
    struct pfs_object *object = &walk.entry.object;
    if (walk.entry.is_directory != 0) {
        return -FILING_NOT_FOUND;
    }
    if (from > object->length || length > object->length - from) {
        return -FILING_OUTSIDE_FILE;
    }
    while (length != 0 && result >= 0) {
        const uint32_t room = PFS_BLOCK_SIZE - (from % PFS_BLOCK_SIZE);
        const uint32_t some = length < room ? length : room;

        result = read_part(fs, object, from, some, bytes);
        bytes += some;
        from += some;
        length -= some;
    }
    return result;
}

const struct filing_system pfs_system = {
    .find = find,
    .list = list,
    .read = read,
    .save = pfs_save,
    .write = pfs_write,
    .set = pfs_set,
    .remove = pfs_remove,
    .rename = pfs_rename,
    .make_directory = pfs_make_directory,
};
