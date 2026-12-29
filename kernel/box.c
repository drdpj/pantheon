/* Boxes: starting them, stopping them, and interrupting them. */
#include "desktop.h"

extern const struct image image_panos;
extern const struct image image_monitor;
extern const struct image image_desk;

/* The programs, in the order of enum box_program. */
static const struct {
    const char *name;
    const struct image *image;
    bool has_screen;
} programs[PROGRAM_COUNT] = {
    {"Panos", &image_panos, true},  {"Monitor", &image_monitor, false}, {"", &image_panos, false},
    {"Files", &image_panos, false}, {"Desk", &image_desk, false},
};

struct box boxes[MOST_BOXES];

struct box *box_current;

static char all_options[OPTIONS_SIZE]; /* what the machine was started with */

/* ---- Starting and stopping ---- */

/* Gives a box new memory, and has it begin. The command stays as it was. */
void box_start(struct box *box)
{
    struct shared *shared = box->shared;
    char command[COMMAND_SIZE];

    copy_bytes(command, shared->command, sizeof command);
    for (uint32_t i = 0; i < SHARED_PAGES; i++) {
        clear_bytes(box->pages[i], PAGE_SIZE);
    }
    copy_bytes(shared->command, command, sizeof command);
    copy_bytes(shared->options, all_options, sizeof all_options);
    shared->number = (uint32_t)(box - boxes) + 1;
    shared->ticks = kernel_ticks;
    shared->program = box->program;
    shared->has_keyboard = window_in_front() && window_in_front()->box == box;
    schedule_forget(box);
    machine_begin(box);
    box->has_screen = programs[box->program].has_screen;
    box->has_tick = false;
    box->has_key = false;
    box->reason = 0;
    box->used = 0;
    box->used_last = 0;
    box->state = BOX_READY;
    if (!space_make(&box->space, box->image, box->pages) || !window_start_box(box)) {
        box_stop(box, STOPPED_NO_MEMORY);
    }
}

bool box_show_screen(struct box *box)
{
    box->has_screen = true;
    return window_start_box(box);
}

/* The name of a program from its command: "adfs::0.$.Paint-rif picture" is Paint. */
static void name_after_command(struct box *box, const char *command)
{
    uint32_t length = 0;

    while (*command && *command != '\n') {
        command++;
    }
    for (command++; *command > ' ' && *command != '-'; command++) {
        if (*command == '!' || *command == '.' || *command == ':') {
            length = 0;
        } else if (length < sizeof box->name - 1) {
            box->name[length] = *command;
            length++;
        }
    }
    box->name[length] = 0;
    if (box->name[0] >= 'a' && box->name[0] <= 'z') {
        box->name[0] = (char)(box->name[0] - 'a' + 'A');
    }
}

/* Gives a box its program and its name. Those with Panos have a number. */
static void set_program(struct box *box, enum box_program program, const char *command)
{
    const uint32_t number = (uint32_t)(box - boxes) + 1;
    uint32_t length = 0;

    box->program = program;
    box->image = programs[program].image;
    copy_text(box->name, programs[program].name, sizeof box->name);
    if (program == PROGRAM_PANOS) {
        while (box->name[length]) {
            length++;
        }
        box->name[length] = ' ';
        if (number >= 10) {
            length++;
            box->name[length] = (char)('0' + (number / 10));
        }
        box->name[length + 1] = (char)('0' + (number % 10));
        box->name[length + 2] = 0;
    } else if (program == PROGRAM_RUN) {
        name_after_command(box, command);
    }
}

int32_t box_start_new(enum box_program program, const char *command, uint32_t length,
                      bool is_wanted)
{
    const uint32_t first = program == PROGRAM_DESK ? DESK_BOX : 0;
    const uint32_t end = program == PROGRAM_DESK ? MOST_BOXES : DESK_BOX;
    uint32_t i = first;

    while (i < end && boxes[i].state != BOX_FREE) {
        i++;
    }
    if (i == end || !box_take_pages(&boxes[i])) {
        return CALL_NO_ROOM;
    }
    /* The page is zeros, so there is one after the command. */
    copy_bytes(boxes[i].shared->command, command,
               length < COMMAND_SIZE - 1 ? length : COMMAND_SIZE - 1);
    set_program(&boxes[i], program, boxes[i].shared->command);
    boxes[i].is_wanted = is_wanted;
    box_start(&boxes[i]);
    return (int32_t)i + 1;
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
    static const char paint[] = "\npc:paint\n";

    static const struct {
        enum box_program program;
        const char *command;
        uint32_t length;
    } all[] = {
        {PROGRAM_PANOS, "", 0},
        {PROGRAM_PANOS, "", 0},
        {PROGRAM_PANOS, "", 0},
        {PROGRAM_MONITOR, "", 0},
        {PROGRAM_RUN, paint, sizeof paint - 1},
    };

    const uint32_t count = has_option(options, "all") ? sizeof all / sizeof *all : 1;

    copy_text(all_options, options, sizeof all_options);
    for (uint32_t i = 0; i < count; i++) {
        (void)box_start_new(all[i].program, all[i].command, all[i].length, false);
    }
    (void)box_start_new(PROGRAM_DESK, "", 0, false);
}

/* Says why a box stopped. picture.c shows this on its screen. */
static void set_message(struct box *box)
{
    enum {
        PAPER_COLOUR = 0x400000,
        INK_COLOUR = 0xFFFFFF,
    };

    static const char digits[] = "0123456789";
    char text[] = "This box stopped: exception ??";
    const uint32_t end = sizeof text - 1;

    if (box->reason == STOPPED_ITSELF) {
        copy_text(box->message, "This box stopped by itself", sizeof box->message);
    } else if (box->reason == STOPPED_BY_USER) {
        copy_text(box->message, "This box was stopped", sizeof box->message);
    } else if (box->reason == STOPPED_NO_MEMORY) {
        copy_text(box->message, "There is no memory for this box", sizeof box->message);
    } else {
        text[end - 2] = digits[box->reason / 10 % 10];
        text[end - 1] = digits[box->reason % 10];
        copy_text(box->message, text, sizeof box->message);
    }
    box->shared->colours[0] = PAPER_COLOUR;
    box->shared->colours[1] = INK_COLOUR;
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
    set_message(box);
    if (!window_stop_box(box)) {
        box->state = BOX_FREE;
    }
    space_use(0);
    space_destroy(&box->space);
    log_line(box, "stopped", 7);
    log_number(reason);
    if (box->state == BOX_FREE) {
        box_forget_pages(box);
    }
}

/* There is always a desk. If it has stopped, it begins again, but not at once: if it stops each
   time, the others must still have their turns. */
void box_tick(void)
{
    enum {
        TICKS_IN_SECOND = 100,
    };
    struct box *desk = &boxes[DESK_BOX];

    if (kernel_ticks % TICKS_IN_SECOND != 0) {
        return;
    }
    if (desk->state == BOX_FREE) {
        (void)box_start_new(PROGRAM_DESK, "", 0, false);
    } else if (desk->state == BOX_STOPPED) {
        box_start(desk);
    }
}

void box_stop(struct box *box, uint32_t reason)
{
    const bool is_done = reason == STOPPED_ITSELF && box->program != PROGRAM_PANOS;

    end(box, is_done ? BOX_FREE : BOX_STOPPED, reason);
}

void box_close(struct box *box)
{
    end(box, BOX_FREE, STOPPED_BY_USER);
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
    for (uint32_t i = 0; i < boxes_used_count; i++) {
        boxes_used[i]->is_woken = true;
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
