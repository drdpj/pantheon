/* The calls that boxes make. calls.h says what each does. A box can give any arguments at all, so
   each piece of its memory is checked before the kernel uses it. The address may be an odd one,
   which not every processor allows for a word. copy_bytes sees to that. */
#include "desktop.h"
#include "../../decompile/hardware/hardware.h"

enum {
    DISC_BLOCK = 512,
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

static int32_t log_call(struct box *box, const struct call_arguments *is)
{
    if (is->b > PAGE_SIZE || !can_read(box, is->a, is->b)) {
        return CALL_REFUSED;
    }
    log_line(box, pointer(is->a), is->b);
    return 0;
}

static int32_t date_call(struct box *box, const struct call_arguments *is)
{
    struct date now;

    if (!can_write(box, is->a, sizeof(struct calls_date))) {
        return CALL_REFUSED;
    }
    hardware_read_date(&now);
    const struct calls_date date = {now.year, now.month, now.day, now.hour, now.minute, now.second};
    copy_bytes(pointer(is->a), &date, sizeof date);
    return 0;
}

static int32_t list_call(struct box *box, const struct call_arguments *is)
{
    static struct box_report reports[MOST_BOXES];

    if (!can_write(box, is->a, sizeof reports)) {
        return CALL_REFUSED;
    }
    box_list(reports);
    copy_bytes(pointer(is->a), reports, sizeof reports);
    return 0;
}

static int32_t code_call(struct box *box, const struct call_arguments *is)
{
    if (!can_read(box, is->a, is->b)) {
        return CALL_REFUSED;
    }
    machine_sync_code(is->a, is->b);
    return 0;
}

/* The monitor has no use for this. The rogue is in its place in a test, and would fill every box.
 */
static int32_t start_call(struct box *box, const struct call_arguments *is)
{
    const bool may_start = box->program != PROGRAM_MONITOR;

    if (!may_start || is->a >= PROGRAM_COUNT || is->a == PROGRAM_DESK || is->c >= COMMAND_SIZE ||
        !can_read(box, is->b, is->c)) {
        return CALL_REFUSED;
    }
    /* Only what the user is using now may put another in its place. */
    const struct window *front = window_in_front();
    const bool is_wanted = box->program == PROGRAM_DESK || (front && front->box == box);
    const int32_t number = box_start_new((enum box_program)is->a, pointer(is->b), is->c, is_wanted);

    return number;
}

static int32_t show_call(struct box *box, const struct call_arguments *is)
{
    char name[sizeof box->name] = {0};

    if (box->program != PROGRAM_DESK || is->c >= sizeof name || !can_read(box, is->b, is->c)) {
        return CALL_REFUSED;
    }
    copy_bytes(name, pointer(is->b), is->c);
    return window_choose_program(is->a, name);
}

/* The box can be null, for silence. */
void sound_play_for(const struct box *box)
{
    hardware_play(box ? box->note : 0);
}

static int32_t play_call(struct box *box, const struct call_arguments *is)
{
    const struct window *front = window_in_front();

    box->note = is->a;
    if (front && front->box == box) {
        sound_play_for(box);
    }
    return 0;
}

/* Reading and writing need the lock, so that no box can spoil what another is doing. */
static int32_t disc_transfer(struct box *box, const struct call_arguments *is, bool writes)
{
    if (is->c > DISC_MOST_BLOCKS || !disc_is_locked_by(box)) {
        return CALL_REFUSED;
    }
    if (writes) {
        cache_forget_all(is->a, is->b, is->c);
        return can_read(box, is->d, is->c * DISC_BLOCK)
                   ? disc_write(is->a, is->b, is->c, pointer(is->d))
                   : CALL_REFUSED;
    }
    return can_write(box, is->d, is->c * DISC_BLOCK)
               ? disc_read(is->a, is->b, is->c, pointer(is->d))
               : CALL_REFUSED;
}

/* The same, for the pages that the kernel keeps. */
static int32_t cache_call(struct box *box, const struct call_arguments *is)
{
    if (is->a >= MOST_DISCS_KEPT || !disc_is_locked_by(box)) {
        return CALL_REFUSED;
    }
    switch (is->number) {
    case CALL_CACHE_READ:
        return can_write(box, is->c, PAGE_SIZE) ? cache_read(is->a, is->b, pointer(is->c))
                                                : CALL_REFUSED;
    case CALL_CACHE_WRITE:
        return can_read(box, is->c, PAGE_SIZE)
                   ? cache_write(is->a, is->b, pointer(is->c), is->d != 0)
                   : CALL_REFUSED;
    case CALL_CACHE_IS_WRITTEN:
        return cache_is_written(is->a, is->b);
    case CALL_CACHE_FORGET:
        cache_forget(is->a, is->b);
        return 0;
    case CALL_CACHE_SYNC:
        return cache_sync(is->a);
    default:
        return CALL_REFUSED;
    }
}

static int32_t pipe_open_call(struct box *box, const struct call_arguments *is)
{
    if (is->b == 0 || is->b > PIPE_NAME_SIZE || !can_read(box, is->a, is->b)) {
        return CALL_REFUSED;
    }
    return pipe_open(box, pointer(is->a), is->b, is->c != 0);
}

static int32_t pipe_read_call(struct box *box, const struct call_arguments *is)
{
    return can_write(box, is->b, is->c) ? pipe_read(box, is->a, pointer(is->b), is->c)
                                        : CALL_REFUSED;
}

static int32_t pipe_write_call(struct box *box, const struct call_arguments *is)
{
    return can_read(box, is->b, is->c) ? pipe_write(box, is->a, pointer(is->b), is->c)
                                       : CALL_REFUSED;
}

/* ---- Choosing one ---- */

static int32_t box_call(struct box *box, const struct call_arguments *is)
{
    switch (is->number) {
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
    case CALL_BOX_START:
        return start_call(box, is);
    case CALL_SCREEN_SHOW:
        return box_show_screen(box) ? 0 : CALL_NO_ROOM;
    case CALL_DESK_SHOW:
        return show_call(box, is);
    case CALL_CODE:
        return code_call(box, is);
    default:
        return CALL_REFUSED;
    }
}

static int32_t file_call(struct box *box, const struct call_arguments *is)
{
    const char *const path = pointer(is->b);

    if (is->c == 0 || is->c > OPEN_PATH_SIZE || !can_read(box, is->b, is->c)) {
        return CALL_REFUSED;
    }
    switch (is->number) {
    case CALL_FILE_OPEN:
        return open_files_add(box, is->a, path, is->c, is->d != 0);
    case CALL_FILE_CLOSE:
        return open_files_remove(box, is->a, path, is->c, is->d != 0);
    default:
        return open_files_can_change(box, is->a, path, is->c);
    }
}

static int32_t device_call(struct box *box, const struct call_arguments *is)
{
    switch (is->number) {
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
    const struct call_arguments is = machine_get_call(box);
    int32_t result;

    if (is.number == CALL_END_INTERRUPT) {
        machine_end_interrupt(box, is.a);
        return;
    }
    if (is.number >= CALL_WINDOW_OPEN && is.number <= CALL_WINDOW_EVENT) {
        result = window_call(box, is.number, is.a, is.b, is.c);
    } else if (is.number >= CALL_DISC_SIZE && is.number <= CALL_PIPE_CLOSE) {
        result = device_call(box, &is);
    } else if (is.number >= CALL_FILE_OPEN && is.number <= CALL_FILE_CAN_CHANGE) {
        result = file_call(box, &is);
    } else if (is.number >= CALL_CACHE_READ && is.number <= CALL_CACHE_SYNC) {
        result = cache_call(box, &is);
    } else {
        result = box_call(box, &is);
    }
    machine_set_result(box, result);
}
