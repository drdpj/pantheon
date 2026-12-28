/* The calls that boxes make. calls.h says what each does. A box can give any arguments at all, so
   each piece of its memory is checked before the kernel uses it. */
#include "desktop.h"
#include "../../decompile/x86/pc.h"

enum {
    DISC_BLOCK = 512,
};

struct arguments {
    uint32_t a, b, c, d;
};

static void *pointer(uint32_t address)
{
    return (void *)(uintptr_t)address;
}

/* May a box have this piece of its memory read, or written? */
static bool can_read(struct box *box, uint32_t address, uint32_t length)
{
    return space_prepare(&box->space, address, length, false);
}

static bool can_write(struct box *box, uint32_t address, uint32_t length)
{
    return space_prepare(&box->space, address, length, true);
}

/* ---- Each group of calls ---- */

static int32_t log_call(struct box *box, const struct arguments *is)
{
    if (is->b > PAGE_SIZE || !can_read(box, is->a, is->b)) {
        return CALL_REFUSED;
    }
    log_line(box, pointer(is->a), is->b);
    return 0;
}

static int32_t date_call(struct box *box, const struct arguments *is)
{
    struct date now;

    if (!can_write(box, is->a, sizeof(struct calls_date))) {
        return CALL_REFUSED;
    }
    hardware_read_date(&now);
    const struct calls_date date = {now.year, now.month, now.day, now.hour, now.minute, now.second};
    *(struct calls_date *)pointer(is->a) = date;
    return 0;
}

static int32_t list_call(struct box *box, const struct arguments *is)
{
    if (!can_write(box, is->a, MOST_BOXES * sizeof(struct box_report))) {
        return CALL_REFUSED;
    }
    box_list(pointer(is->a));
    return 0;
}

/* The box can be null, for silence. */
void sound_play_for(const struct box *box)
{
    hardware_play(box ? box->note : 0);
}

static int32_t play_call(struct box *box, const struct arguments *is)
{
    const struct window *front = window_in_front();

    box->note = is->a;
    if (front && front->box == box) {
        sound_play_for(box);
    }
    return 0;
}

/* Reading and writing need the lock, so that no box can spoil what another is doing. */
static int32_t disc_transfer(struct box *box, const struct arguments *is, bool writes)
{
    if (is->c > DISC_MOST_BLOCKS || !disc_is_locked_by(box)) {
        return CALL_REFUSED;
    }
    if (writes) {
        return can_read(box, is->d, is->c * DISC_BLOCK)
                   ? disc_write(is->a, is->b, is->c, pointer(is->d))
                   : CALL_REFUSED;
    }
    return can_write(box, is->d, is->c * DISC_BLOCK)
               ? disc_read(is->a, is->b, is->c, pointer(is->d))
               : CALL_REFUSED;
}

static int32_t pipe_open_call(struct box *box, const struct arguments *is)
{
    if (is->b == 0 || is->b > PIPE_NAME_SIZE || !can_read(box, is->a, is->b)) {
        return CALL_REFUSED;
    }
    return pipe_open(box, pointer(is->a), is->b, is->c != 0);
}

static int32_t pipe_read_call(struct box *box, const struct arguments *is)
{
    return can_write(box, is->b, is->c) ? pipe_read(box, is->a, pointer(is->b), is->c)
                                        : CALL_REFUSED;
}

static int32_t pipe_write_call(struct box *box, const struct arguments *is)
{
    return can_read(box, is->b, is->c) ? pipe_write(box, is->a, pointer(is->b), is->c)
                                       : CALL_REFUSED;
}

/* ---- Choosing one ---- */

static int32_t box_call(struct box *box, uint32_t number, const struct arguments *is)
{
    switch (number) {
    case CALL_DELIVER:
        return 0;
    case CALL_WAIT:
        box->state = BOX_WAITING;
        return 0;
    case CALL_STOP:
        box_stop(box, STOPPED_ITSELF);
        return 0;
    case CALL_LOG:
        return log_call(box, is);
    case CALL_DATE:
        return date_call(box, is);
    case CALL_PLAY:
        return play_call(box, is);
    case CALL_LIST:
        return list_call(box, is);
    default:
        return CALL_REFUSED;
    }
}

static int32_t device_call(struct box *box, uint32_t number, const struct arguments *is)
{
    switch (number) {
    case CALL_DISC_SIZE:
        return (int32_t)disc_size(is->a);
    case CALL_DISC_READ:
        return disc_transfer(box, is, false);
    case CALL_DISC_WRITE:
        return disc_transfer(box, is, true);
    case CALL_DISC_LOCK:
        return disc_lock(box);
    case CALL_DISC_UNLOCK:
        return disc_unlock(box, is->a != 0);
    case CALL_PIPE_OPEN:
        return pipe_open_call(box, is);
    case CALL_PIPE_READ:
        return pipe_read_call(box, is);
    case CALL_PIPE_WRITE:
        return pipe_write_call(box, is);
    case CALL_PIPE_COUNT:
        return pipe_count(box, is->a);
    case CALL_PIPE_CLOSE:
        return pipe_close(box, is->a, is->b != 0);
    default:
        return CALL_REFUSED;
    }
}

void calls_obey(struct box *box)
{
    const struct registers *registers = &box->registers;
    const uint32_t number = registers->eax;
    const struct arguments is = {registers->ebx, registers->ecx, registers->edx, registers->esi};
    int32_t result;

    if (number >= CALL_WINDOW_OPEN && number <= CALL_WINDOW_EVENT) {
        result = window_call(box, number, is.a, is.b, is.c);
    } else if (number >= CALL_DISC_SIZE && number <= CALL_PIPE_CLOSE) {
        result = device_call(box, number, &is);
    } else {
        result = box_call(box, number, &is);
    }
    box->registers.eax = (uint32_t)result;
}
