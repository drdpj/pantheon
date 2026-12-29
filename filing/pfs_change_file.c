/* The changes that a filing system must be able to make. Each is one whole change: pfs_change makes
   it the truth, or forgets it. */
#include "pfs_private.h"

/* What the procedures below have in common. Not all of them use all of this. */
struct request {
    const char *path;
    const char *new_path;
    const struct file *file;
    const uint8_t *data;
    uint32_t from;
    uint32_t length;
};

/* Fails if a file may not be changed. */
static result_t check_change(const struct pfs_entry *entry)
{
    if (entry->is_directory != 0) {
        return -FILING_ALREADY_EXISTS;
    }
    return (entry->attributes & FILE_LOCKED) != 0 ? -FILING_LOCKED : 0;
}

/* Gives a new object a number that no other has had. */
static void start_object(struct pfs *fs, struct pfs_entry *entry)
{
    const struct pfs_object empty = {.id = fs->work.next_id};

    entry->object = empty;
    fs->work.next_id++;
}

/* Puts the entry that a walk leads to in its directory, in place of any with that name. */
static result_t put_entry(struct pfs *fs, struct pfs_walk *walk, const struct pfs_entry *entry)
{
    struct pfs_object *directory = &walk->steps[walk->count - 1].directory;
    const uint32_t index = walk->steps[walk->count - 1].index;
    const result_t result = walk->is_found ? pfs_directory_replace(fs, directory, index, entry)
                                           : pfs_directory_insert(fs, directory, index, entry);

    return result < 0 ? result : pfs_update(fs, walk);
}

/* ---- Contents ---- */

/* Writes a part of one block of a file. What isn't written stays as it was. */
static result_t write_part(struct pfs *fs, struct pfs_object *object, uint32_t from,
                           uint32_t length, const uint8_t *data)
{
    const uint32_t number = from / PFS_BLOCK_SIZE;
    struct pfs_pointer old = {0};
    struct pfs_pointer new;
    result_t result = 0;

    if (number < pfs_file_blocks(object->length)) {
        result = pfs_tree_get(fs, object, 0, number, &old);
    }
    if (result >= 0 && length != PFS_BLOCK_SIZE) {
        result = pfs_read_data(fs, &old, fs->data);
        bytes_copy((uint8_t *)fs->data + (from % PFS_BLOCK_SIZE), data, length);
        data = (const uint8_t *)fs->data;
    }
    if (result >= 0) {
        result = pfs_write_data(fs, &new, data);
    }
    if (result >= 0) {
        result = pfs_map_release(fs, old.block);
    }
    return result < 0 ? result : pfs_tree_set(fs, object, number, &new);
}

/* Writes at a place that isn't after the end. */
static result_t write_contents(struct pfs *fs, struct pfs_object *object, uint32_t from,
                               uint32_t length, const uint8_t *data)
{
    result_t result = 0;

    while (length != 0 && result >= 0) {
        const uint32_t room = PFS_BLOCK_SIZE - (from % PFS_BLOCK_SIZE);
        const uint32_t some = length < room ? length : room;

        result = write_part(fs, object, from, some, data);
        data += some;
        from += some;
        length -= some;
        if (result >= 0 && from > object->length) {
            object->length = from;
        }
    }
    return result < 0 ? result : pfs_tree_finish(fs);
}

static result_t free_contents(struct pfs *fs, struct pfs_object *object)
{
    return pfs_tree_cut(fs, object, pfs_file_blocks(object->length), 0);
}

/* ---- Files ---- */

static result_t save(struct pfs *fs, const void *arguments)
{
    const struct request *is = arguments;
    struct pfs_walk walk;
    result_t result = pfs_walk(fs, is->path, &walk);

    if (result >= 0 && walk.is_found) {
        result = check_change(&walk.entry);
    }
    if (result < 0) {
        return result;
    }
    struct pfs_object old = walk.entry.object;
    struct pfs_entry new = walk.entry; /* with its name, as it was first written */
    new.load = is->file->load;
    new.execute = is->file->execute;
    new.attributes = is->file->attributes;
    start_object(fs, &new);
    result = write_contents(fs, &new.object, 0, is->file->length, is->data);
    if (result >= 0) {
        result = free_contents(fs, &old);
    }
    return result < 0 ? result : put_entry(fs, &walk, &new);
}

result_t pfs_save(struct volume *volume, const char *path, const struct file *file,
                  const void *data)
{
    const struct request request = {.path = path, .file = file, .data = data};

    return pfs_change((struct pfs *)volume, save, &request, false);
}

static result_t write(struct pfs *fs, const void *arguments)
{
    const struct request *is = arguments;
    struct pfs_walk walk;
    result_t result = pfs_find(fs, is->path, &walk);

    if (result >= 0) {
        result = walk.entry.is_directory != 0 ? -FILING_NOT_FOUND : check_change(&walk.entry);
    }
    if (result < 0) {
        return result;
    }
    if (is->from > walk.entry.object.length) {
        return -FILING_OUTSIDE_FILE;
    }
    if (is->length > UINT32_MAX - is->from) {
        return -FILING_DISC_FULL;
    }
    result = write_contents(fs, &walk.entry.object, is->from, is->length, is->data);
    return result < 0 ? result : put_entry(fs, &walk, &walk.entry);
}

result_t pfs_write(struct volume *volume, const char *path, uint32_t from, uint32_t length,
                   const void *data)
{
    const struct request request = {.path = path, .from = from, .length = length, .data = data};

    return pfs_change((struct pfs *)volume, write, &request, false);
}

/* ---- Entries ---- */

static result_t set(struct pfs *fs, const void *arguments)
{
    const struct request *is = arguments;
    struct pfs_walk walk;
    const result_t result = pfs_find(fs, is->path, &walk);

    if (result < 0 || walk.is_root) {
        return result;
    }
    walk.entry.load = is->file->load;
    walk.entry.execute = is->file->execute;
    walk.entry.attributes = is->file->attributes;
    return put_entry(fs, &walk, &walk.entry);
}

result_t pfs_set(struct volume *volume, const char *path, const struct file *file)
{
    const struct request request = {.path = path, .file = file};

    return pfs_change((struct pfs *)volume, set, &request, true);
}

static result_t make_directory(struct pfs *fs, const void *arguments)
{
    const struct request *is = arguments;
    struct pfs_walk walk;
    const result_t result = pfs_walk(fs, is->path, &walk);

    if (result < 0 || walk.is_found) {
        return result < 0 ? result : -FILING_ALREADY_EXISTS;
    }
    walk.entry.is_directory = 1;
    walk.entry.attributes = FILE_READ | FILE_WRITE;
    start_object(fs, &walk.entry);
    return put_entry(fs, &walk, &walk.entry);
}

result_t pfs_make_directory(struct volume *volume, const char *path)
{
    const struct request request = {.path = path};

    return pfs_change((struct pfs *)volume, make_directory, &request, false);
}

/* Takes an entry out of its directory. Its contents stay. */
static result_t take_entry(struct pfs *fs, struct pfs_walk *walk)
{
    const result_t result = pfs_directory_remove(fs, &walk->steps[walk->count - 1].directory,
                                                 walk->steps[walk->count - 1].index);

    return result < 0 ? result : pfs_update(fs, walk);
}

static result_t remove(struct pfs *fs, const void *arguments)
{
    const struct request *is = arguments;
    struct pfs_walk walk;
    result_t result = pfs_find(fs, is->path, &walk);

    if (result < 0) {
        return result;
    }
    if (walk.is_root) {
        return -FILING_BAD_NAME;
    }
    if ((walk.entry.attributes & FILE_LOCKED) != 0) {
        return -FILING_LOCKED;
    }
    if (walk.entry.is_directory != 0) {
        /* An empty one has no blocks. */
        result = walk.entry.object.length != 0 ? -FILING_DIRECTORY_NOT_EMPTY : 0;
    } else {
        result = free_contents(fs, &walk.entry.object);
    }
    return result < 0 ? result : take_entry(fs, &walk);
}

result_t pfs_remove(struct volume *volume, const char *path)
{
    const struct request request = {.path = path};

    return pfs_change((struct pfs *)volume, remove, &request, true);
}

/* ---- Renaming ---- */

/* Is the place that a walk leads to inside some directory? */
static bool is_inside(const struct pfs_walk *walk, const struct pfs_entry *directory)
{
    for (uint32_t i = 0; i < walk->count; i++) {
        if (walk->steps[i].directory.id == directory->object.id) {
            return true;
        }
    }
    return false;
}

static result_t rename(struct pfs *fs, const void *arguments)
{
    const struct request *is = arguments;
    struct pfs_walk walk;
    result_t result = pfs_find(fs, is->path, &walk);
    struct pfs_entry entry = walk.entry;

    if (result >= 0 && walk.is_root) {
        result = -FILING_BAD_NAME;
    }
    if (result >= 0 && (entry.attributes & FILE_LOCKED) != 0) {
        result = -FILING_LOCKED;
    }
    if (result >= 0) {
        result = pfs_walk(fs, is->new_path, &walk);
    }
    if (result < 0) {
        return result;
    }
    /* A file can be given its own name with other capitals. */
    if (walk.is_root || (walk.is_found && walk.entry.object.id != entry.object.id)) {
        return -FILING_ALREADY_EXISTS;
    }
    if (entry.is_directory != 0 && is_inside(&walk, &entry)) {
        return -FILING_BAD_RENAME;
    }
    /* The old entry goes first. That can change where the new one belongs. */
    result = pfs_find(fs, is->path, &walk);
    if (result >= 0) {
        result = take_entry(fs, &walk);
    }
    if (result >= 0) {
        result = pfs_walk(fs, is->new_path, &walk);
    }
    if (result < 0) {
        return result;
    }
    /* It wasn't found, so this has only the new name. */
    bytes_copy((uint8_t *)entry.name, (const uint8_t *)walk.entry.name, sizeof entry.name);
    return put_entry(fs, &walk, &entry);
}

result_t pfs_rename(struct volume *volume, const char *from, const char *to)
{
    const struct request request = {.path = from, .new_path = to};

    return pfs_change((struct pfs *)volume, rename, &request, true);
}
