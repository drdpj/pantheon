/* Boxes: starting them, stopping them, and interrupting them. */
#include "desktop.h"

extern const struct image image_panos;
extern const struct image image_monitor;
extern const struct image image_paint;
extern const struct image image_desk;

/* The programs, in the order of enum box_program. */
static const struct {
    const char *name;
    const struct image *image;
    bool has_picture;
} programs[PROGRAM_COUNT] = {
    {"Panos", &image_panos, true},  {"Monitor", &image_monitor, false},
    {"Paint", &image_paint, false}, {"Files", &image_panos, false},
    {"Desk", &image_desk, false},
};

struct box boxes[MOST_BOXES];

struct box *box_current;

/* What each box shares with the kernel. It needs whole pages. */
static union {
    struct shared shared;
    uint8_t pages[(sizeof(struct shared) + PAGE_SIZE - 1) / PAGE_SIZE * PAGE_SIZE];
} shares[MOST_BOXES] __attribute__((aligned(PAGE_SIZE)));

/* ---- Starting and stopping ---- */

/* Gives a box new memory, and has it begin. The options stay as they were. */
void box_start(struct box *box)
{
    struct shared *shared = box->shared;
    char options[OPTIONS_SIZE];

    copy_bytes(options, shared->options, sizeof options);
    clear_bytes(shared, sizeof *shared);
    copy_bytes(shared->options, options, sizeof options);
    shared->number = (uint32_t)(box - boxes) + 1;
    shared->ticks = kernel_ticks;
    shared->program = box->program;
    shared->has_keyboard = window_in_front() && window_in_front()->box == box;
    schedule_forget(box);
    machine_begin(box);
    box->has_tick = false;
    box->has_key = false;
    box->reason = 0;
    box->state = BOX_READY;
    if (!space_make(&box->space, box->image, shared)) {
        box_stop(box, STOPPED_NO_MEMORY);
        return;
    }
    window_start_box(box);
}

/* Gives a box its program and its name. Those with Panos have a number. */
static void set_program(struct box *box, enum box_program program)
{
    const uint32_t number = (uint32_t)(box - boxes) + 1;
    uint32_t length = 0;

    box->program = program;
    box->image = programs[program].image;
    box->has_picture = programs[program].has_picture;
    copy_text(box->name, programs[program].name, sizeof box->name);
    if (program == PROGRAM_PANOS) {
        while (box->name[length]) {
            length++;
        }
        box->name[length] = ' ';
        box->name[length + 1] = (char)('0' + number);
    }
}

int32_t box_start_new(enum box_program program, const char *command, uint32_t length,
                      bool is_wanted)
{
    for (uint32_t i = 0; i < MOST_BOXES; i++) {
        struct box *box = &boxes[i];

        if (box->state != BOX_FREE || (i == DESK_BOX) != (program == PROGRAM_DESK)) {
            continue;
        }
        set_program(box, program);
        box->is_wanted = is_wanted;
        box_start(box);
        for (uint32_t c = 0; c < length && c < COMMAND_SIZE - 1; c++) {
            box->shared->command[c] = command[c];
        }
        return (int32_t)i + 1;
    }
    return CALL_NO_ROOM;
}

/* Is a word among the options? */
static bool has_option(const char *options, const char *word)
{
    for (uint32_t i = 0; options[i]; i++) {
        uint32_t length = 0;

        while (word[length] && options[i + length] == word[length]) {
            length++;
        }
        if (!word[length] && (i == 0 || options[i - 1] == ' ') &&
            (options[i + length] == 0 || options[i + length] == ' ')) {
            return true;
        }
    }
    return false;
}

/* With the option "all", there are three boxes with Panos, the monitor and the paint program, as
   the tests want. */
void box_start_all(const char *options)
{
    static const enum box_program all[] = {
        PROGRAM_PANOS, PROGRAM_PANOS, PROGRAM_PANOS, PROGRAM_MONITOR, PROGRAM_PAINT,
    };

    const uint32_t count = has_option(options, "all") ? sizeof all / sizeof *all : 1;

    for (uint32_t i = 0; i < MOST_BOXES; i++) {
        struct shared *shared = &shares[i].shared;

        boxes[i].shared = shared;
        for (uint32_t c = 0; options[c] && c < OPTIONS_SIZE - 1; c++) {
            shared->options[c] = options[c];
        }
    }
    for (uint32_t i = 0; i < count; i++) {
        (void)box_start_new(all[i], "", 0, false);
    }
    (void)box_start_new(PROGRAM_DESK, "", 0, false);
}

/* Writes why a box stopped, on its own picture. */
static void show_reason(struct box *box)
{
    static const char digits[] = "0123456789";
    char text[] = "This box stopped: exception ??";
    const uint32_t end = sizeof text - 1;

    picture_clear(box);
    if (box->reason == STOPPED_ITSELF) {
        picture_write_text(box, 0, "This box stopped by itself");
    } else if (box->reason == STOPPED_BY_USER) {
        picture_write_text(box, 0, "This box was stopped");
    } else if (box->reason == STOPPED_NO_MEMORY) {
        picture_write_text(box, 0, "There is no memory for this box");
    } else {
        text[end - 2] = digits[box->reason / 10 % 10];
        text[end - 1] = digits[box->reason % 10];
        picture_write_text(box, 0, text);
    }
    picture_write_text(box, 1, "Press Return to start it again");
}

/* Takes back all that the box had. The others go on. */
static void end(struct box *box, enum box_state state, uint32_t reason)
{
    box->state = state;
    box->reason = reason;
    box->note = 0;
    disc_forget(box);
    open_files_forget(box);
    pipe_forget(box);
    window_stop_box(box);
    space_use(0);
    space_destroy(&box->space);
    log_line(box, "stopped", 7);
    log_number(reason);
}

/* There is always a desk. If it has stopped, it begins again, but not at once: if it stops each
   time, the others must still have their turns. */
void box_tick(void)
{
    enum {
        TICKS_IN_SECOND = 100,
    };
    struct box *desk = &boxes[DESK_BOX];

    if (kernel_ticks % TICKS_IN_SECOND == 0 && desk->state <= BOX_STOPPED) {
        set_program(desk, PROGRAM_DESK);
        box_start(desk);
    }
}

void box_stop(struct box *box, uint32_t reason)
{
    const bool is_done = reason == STOPPED_ITSELF && !box->has_picture;

    end(box, is_done ? BOX_FREE : BOX_STOPPED, reason);
    show_reason(box);
}

void box_close(struct box *box)
{
    end(box, BOX_FREE, STOPPED_BY_USER);
    show_reason(box);
}

/* ---- Interrupting ---- */

void box_interrupt(struct box *box, uint32_t number, uint32_t error)
{
    if (box->image->interrupt == 0 || !machine_interrupt(box, number, error)) {
        box_stop(box, number);
        return;
    }
    box->shared->allowed = 0;
}

void box_wake_all(void)
{
    for (uint32_t i = 0; i < MOST_BOXES; i++) {
        boxes[i].is_woken = true;
    }
}

/* ---- Describing ---- */

void box_list(struct box_report *reports)
{
    const struct window *front = window_in_front();

    for (uint32_t i = 0; i < MOST_BOXES; i++) {
        const struct box *box = &boxes[i];
        struct box_report report = {
            .state = box->state,
            .used = box->used_last,
            .pages = box->space.pages,
            .in_front = front && box == front->box,
            .reason = box->reason,
            .program = box->program,
        };

        for (uint32_t c = 0; box->name[c] && c < sizeof report.name - 1; c++) {
            report.name[c] = box->name[c];
        }
        reports[i] = report;
    }
}
