/* What Panos calls to use a disc: the procedures of its filing system, but with the kernel's lock.
   Before a change they ask the kernel whether another box has the file open. */
#include "../shared/ask.h"
#include "disc_private.h"

/* The filing system that does the work. */
static struct volume *own(struct volume *volume)
{
    return ((struct disc *)volume)->own;
}

static result_t find(struct volume *volume, const char *path, struct file *file)
{
    discs_lock();
    return discs_unlock(false, own(volume)->system->find(own(volume), path, file));
}

static result_t list(struct volume *volume, const char *path, uint32_t index, struct file *file)
{
    discs_lock();
    return discs_unlock(false, own(volume)->system->list(own(volume), path, index, file));
}

static result_t read(struct volume *volume, const char *path, uint32_t from, uint32_t length,
                     void *to)
{
    discs_lock();
    return discs_unlock(false, own(volume)->system->read(own(volume), path, from, length, to));
}

int32_t disc_ask_about(enum call call, struct volume *volume, const char *path, bool writes)
{
    const uint32_t number = (uint32_t)((struct disc *)volume - discs);

    return ask(call, number, address_of(path), String_LengthS(path), writes);
}

/* Takes the lock, to change something. Returns an error if another box has it open. */
static result_t lock_for_change(struct volume *volume, const char *path)
{
    discs_lock();
    return disc_ask_about(CALL_FILE_CAN_CHANGE, volume, path, true) == 1 ? 0 : -FILING_IN_USE;
}

static result_t save(struct volume *volume, const char *path, const struct file *file,
                     const void *data)
{
    const result_t result = lock_for_change(volume, path);

    return result < 0
               ? discs_unlock(false, result)
               : discs_unlock(true, own(volume)->system->save(own(volume), path, file, data));
}

static result_t write(struct volume *volume, const char *path, uint32_t from, uint32_t length,
                      const void *data)
{
    const result_t result = lock_for_change(volume, path);

    return result < 0 ? discs_unlock(false, result)
                      : discs_unlock(true, own(volume)->system->write(own(volume), path, from,
                                                                      length, data));
}

static result_t set(struct volume *volume, const char *path, const struct file *file)
{
    const result_t result = lock_for_change(volume, path);

    return result < 0 ? discs_unlock(false, result)
                      : discs_unlock(true, own(volume)->system->set(own(volume), path, file));
}

static result_t remove(struct volume *volume, const char *path)
{
    const result_t result = lock_for_change(volume, path);

    return result < 0 ? discs_unlock(false, result)
                      : discs_unlock(true, own(volume)->system->remove(own(volume), path));
}

static result_t rename(struct volume *volume, const char *from, const char *to)
{
    const result_t result = lock_for_change(volume, from);

    return result < 0 ? discs_unlock(false, result)
                      : discs_unlock(true, own(volume)->system->rename(own(volume), from, to));
}

static result_t make_directory(struct volume *volume, const char *path)
{
    discs_lock();
    return discs_unlock(true, own(volume)->system->make_directory(own(volume), path));
}

/* With the lock, as another box may be about to change it. */
static result_t open(struct volume *volume, const char *path, bool writes)
{
    discs_lock();
    return discs_unlock(
        false, disc_ask_about(CALL_FILE_OPEN, volume, path, writes) == 1 ? 0 : -FILING_IN_USE);
}

static void close(struct volume *volume, const char *path, bool writes)
{
    (void)disc_ask_about(CALL_FILE_CLOSE, volume, path, writes);
}

const struct filing_system discs_with_lock = {
    .find = find,
    .list = list,
    .read = read,
    .save = save,
    .write = write,
    .set = set,
    .remove = remove,
    .rename = rename,
    .make_directory = make_directory,
    .open = open,
    .close = close,
};
