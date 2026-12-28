/* Pipes: a box writes to one end, and another box reads from the other. A pipe has a name, and
   exists from when either end is opened until both have been closed.

   A writer can finish before anyone reads. Then the pipe keeps what is in it until someone does. */
#include "kernel.h"

enum {
    MOST_PIPES = 8,
    PIPE_SIZE = 32768,
};

/* An end that isn't open has no box. */
struct end {
    const struct box *box;
    bool was_open;
};

struct pipe {
    bool exists;
    char name[PIPE_NAME_SIZE];
    uint32_t name_length;
    struct end reader;
    struct end writer;
    uint32_t first; /* the next byte to read */
    uint32_t count;
    uint8_t bytes[PIPE_SIZE];
};

static struct pipe pipes[MOST_PIPES];

/* ---- Finding one ---- */

static char lower_case(char c)
{
    return c >= 'A' && c <= 'Z' ? (char)(c + ('a' - 'A')) : c;
}

/* Capitals don't matter, as in Panos's names. */
static bool has_name(const struct pipe *pipe, const char *name, uint32_t length)
{
    if (!pipe->exists || pipe->name_length != length) {
        return false;
    }
    for (uint32_t i = 0; i < length; i++) {
        if (pipe->name[i] != lower_case(name[i])) {
            return false;
        }
    }
    return true;
}

/* Returns the pipe with this name, or a new one, or null if there are too many. */
static struct pipe *find_or_make(const char *name, uint32_t length)
{
    struct pipe *unused = 0;

    for (uint32_t i = 0; i < MOST_PIPES; i++) {
        if (has_name(&pipes[i], name, length)) {
            return &pipes[i];
        }
        if (!pipes[i].exists) {
            unused = &pipes[i];
        }
    }
    if (unused) {
        clear_bytes(unused, sizeof *unused);
        unused->exists = true;
        unused->name_length = length;
        for (uint32_t i = 0; i < length; i++) {
            unused->name[i] = lower_case(name[i]);
        }
    }
    return unused;
}

/* The pipe that a box has one end of, or null. The numbers of pipes are for boxes, so they can
   be wrong. */
static struct pipe *own(const struct box *box, uint32_t number, bool writes)
{
    struct pipe *pipe = number < MOST_PIPES ? &pipes[number] : 0;

    if (!pipe || !pipe->exists || (writes ? pipe->writer.box : pipe->reader.box) != box) {
        return 0;
    }
    return pipe;
}

/* ---- Opening and closing ---- */

int32_t pipe_open(const struct box *box, const char *name, uint32_t length, bool writes)
{
    struct pipe *pipe = find_or_make(name, length);

    if (!pipe) {
        return PIPE_NO_ROOM;
    }
    struct end *end = writes ? &pipe->writer : &pipe->reader;
    if (end->was_open) {
        return PIPE_IN_USE;
    }
    end->box = box;
    end->was_open = true;
    box_wake_all();
    return (int32_t)(pipe - pipes);
}

/* A pipe goes when nobody can read what is in it, and nobody is writing. If only the writer has
   been, there may yet be a reader. */
static void close_end(struct pipe *pipe, struct end *end)
{
    end->box = 0;
    if (pipe->reader.was_open && !pipe->reader.box && !pipe->writer.box) {
        pipe->exists = false;
    }
    box_wake_all();
}

/* A box can have both ends of the same pipe, so it says which. */
int32_t pipe_close(const struct box *box, uint32_t number, bool writes)
{
    struct pipe *pipe = own(box, number, writes);

    if (!pipe) {
        return CALL_REFUSED;
    }
    close_end(pipe, writes ? &pipe->writer : &pipe->reader);
    return 0;
}

void pipe_forget(const struct box *box)
{
    for (uint32_t i = 0; i < MOST_PIPES; i++) {
        (void)pipe_close(box, i, true);
        (void)pipe_close(box, i, false);
    }
}

/* ---- Reading and writing ---- */

int32_t pipe_read(const struct box *box, uint32_t number, uint8_t *to, uint32_t room)
{
    struct pipe *pipe = own(box, number, false);

    if (!pipe) {
        return CALL_REFUSED;
    }
    if (pipe->count == 0) {
        return pipe->writer.was_open && !pipe->writer.box ? PIPE_ENDED : LATER;
    }
    const uint32_t length = room < pipe->count ? room : pipe->count;
    for (uint32_t i = 0; i < length; i++) {
        to[i] = pipe->bytes[(pipe->first + i) % PIPE_SIZE];
    }
    pipe->first = (pipe->first + length) % PIPE_SIZE;
    pipe->count -= length;
    box_wake_all();
    return (int32_t)length;
}

int32_t pipe_write(const struct box *box, uint32_t number, const uint8_t *from, uint32_t length)
{
    struct pipe *pipe = own(box, number, true);

    if (!pipe) {
        return CALL_REFUSED;
    }
    if (pipe->reader.was_open && !pipe->reader.box) {
        return PIPE_BROKEN;
    }
    const uint32_t room = PIPE_SIZE - pipe->count;
    if (room == 0) {
        return LATER;
    }
    const uint32_t some = length < room ? length : room;
    for (uint32_t i = 0; i < some; i++) {
        pipe->bytes[(pipe->first + pipe->count + i) % PIPE_SIZE] = from[i];
    }
    pipe->count += some;
    box_wake_all();
    return (int32_t)some;
}

int32_t pipe_count(const struct box *box, uint32_t number)
{
    const struct pipe *pipe = own(box, number, false);

    return pipe ? (int32_t)pipe->count : CALL_REFUSED;
}
