/* The files that are open, in all the boxes. A box can read what another has open, but can't change
   it, delete it or give it another name. That lasts until the other has closed the file, or has
   ended.

   Each box still has its own list, for its own streams, so this is only about the others. A box is
   asked about by Panos in it, before it changes something. One that isn't Panos could change a disc
   without asking, as with everything else about files. */
#include "kernel.h"

enum {
    MOST_IN_A_BOX = 16, /* as many as Panos has */
    MOST_OPEN = MOST_BOXES * MOST_IN_A_BOX,
};

static struct open_file {
    const struct box *box; /* null if this place is free */
    uint32_t disc;
    uint32_t length;
    bool writes;
    char path[OPEN_PATH_SIZE];
} files[MOST_OPEN];

static char small(char c)
{
    return c >= 'A' && c <= 'Z' ? (char)(c - 'A' + 'a') : c;
}

/* Is an open file the one with this path, or inside it? */
static bool is_inside(const struct open_file *file, uint32_t disc, const char *path,
                      uint32_t length)
{
    if (!file->box || file->disc != disc || file->length < length ||
        (file->length > length && file->path[length] != '.')) {
        return false;
    }
    for (uint32_t i = 0; i < length; i++) {
        if (small(file->path[i]) != small(path[i])) {
            return false;
        }
    }
    return true;
}

bool open_files_can_change(const struct box *box, uint32_t disc, const char *path, uint32_t length)
{
    for (uint32_t i = 0; i < MOST_OPEN; i++) {
        if (files[i].box != box && is_inside(&files[i], disc, path, length)) {
            return false;
        }
    }
    return true;
}

bool open_files_add(const struct box *box, uint32_t disc, const char *path, uint32_t length,
                    bool writes)
{
    struct open_file *free = 0;
    uint32_t count = 0;

    if (writes && !open_files_can_change(box, disc, path, length)) {
        return false;
    }
    for (uint32_t i = 0; i < MOST_OPEN; i++) {
        count += files[i].box == box;
        free = files[i].box ? free : &files[i];
    }
    if (count == MOST_IN_A_BOX) {
        return false;
    }
    free->box = box;
    free->disc = disc;
    free->length = length;
    free->writes = writes;
    copy_bytes(free->path, path, length);
    return true;
}

bool open_files_remove(const struct box *box, uint32_t disc, const char *path, uint32_t length,
                       bool writes)
{
    for (uint32_t i = 0; i < MOST_OPEN; i++) {
        struct open_file *const file = &files[i];

        if (file->box == box && file->length == length && file->writes == writes &&
            is_inside(file, disc, path, length)) {
            file->box = 0;
            return true;
        }
    }
    return false;
}

void open_files_forget(const struct box *box)
{
    for (uint32_t i = 0; i < MOST_OPEN; i++) {
        if (files[i].box == box) {
            files[i].box = 0;
        }
    }
}
