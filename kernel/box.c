/* Boxes: starting them, stopping them, and interrupting them. */
#include "desktop.h"

enum {
    USER_CODE = 0x1B,
    USER_DATA = 0x23,
    INTERRUPTS_ON = 0x200, /* in EFLAGS */
    ALWAYS_SET = 0x002,
    CHANGED_BY_BOX = 0xCD5, /* the flags that say what the last instruction found */
};

extern const struct image image_panos;
extern const struct image image_monitor;
extern const struct image image_paint;

struct box boxes[MOST_BOXES] = {
    {.name = "Panos 1", .image = &image_panos}, {.name = "Panos 2", .image = &image_panos},
    {.name = "Panos 3", .image = &image_panos}, {.name = "Monitor", .image = &image_monitor},
    {.name = "Paint", .image = &image_paint},
};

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
    const struct registers first = {
        .eip = box->image->start,
        .cs = USER_CODE,
        .eflags = INTERRUPTS_ON | ALWAYS_SET,
        .esp = box->image->stack,
        .ss = USER_DATA,
    };
    /* These are the x87's state after FNINIT. */
    const struct float_state floats = {{0xFFFF037F, 0xFFFF0000, 0xFFFFFFFF}};
    struct shared *shared = box->shared;
    char options[OPTIONS_SIZE];

    copy_bytes(options, shared->options, sizeof options);
    clear_bytes(shared, sizeof *shared);
    copy_bytes(shared->options, options, sizeof options);
    shared->number = (uint32_t)(box - boxes) + 1;
    shared->ticks = interrupts_ticks;
    schedule_forget(box);
    box->registers = first;
    box->floats = floats;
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

void box_start_all(const char *options)
{
    for (uint32_t i = 0; i < MOST_BOXES; i++) {
        struct shared *shared = &shares[i].shared;

        boxes[i].shared = shared;
        for (uint32_t c = 0; options[c] && c < OPTIONS_SIZE - 1; c++) {
            shared->options[c] = options[c];
        }
        box_start(&boxes[i]);
    }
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

/* Ends a box, and takes back all that it had. The others go on. */
void box_stop(struct box *box, uint32_t reason)
{
    box->state = BOX_STOPPED;
    box->reason = reason;
    box->note = 0;
    disc_forget(box);
    pipe_forget(box);
    window_stop_box(box);
    space_use(0);
    space_destroy(&box->space);
    log_line(box, "stopped", 7);
    log_number(reason);
    show_reason(box);
}

/* ---- Interrupting ---- */

/* Puts the words on the box's stack that the processor puts there for a kernel. If the box may not
   be interrupted, the flags on the stack say so, and its entry leaves it that way. */
void box_interrupt(struct box *box, uint32_t number, uint32_t error)
{
    struct registers *registers = &box->registers;
    const uint32_t flags = box->shared->allowed != 0 ? registers->eflags
                                                     : registers->eflags & ~(uint32_t)INTERRUPTS_ON;
    const uint32_t words[] = {number, error, registers->eip, registers->cs, flags};
    const uint32_t place = registers->esp - sizeof words;

    if (box->image->interrupt == 0 || !space_prepare(&box->space, place, sizeof words, true)) {
        box_stop(box, number);
        return;
    }
    space_use(&box->space);
    copy_bytes((void *)(uintptr_t)place, words, sizeof words);
    registers->esp = place;
    registers->eip = box->image->interrupt;
    registers->eflags = (registers->eflags & CHANGED_BY_BOX) | INTERRUPTS_ON | ALWAYS_SET;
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
        };

        for (uint32_t c = 0; box->name[c] && c < sizeof report.name - 1; c++) {
            report.name[c] = box->name[c];
        }
        reports[i] = report;
    }
}
