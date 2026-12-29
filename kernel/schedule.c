/* Which box goes on. Each has the processor until the next tick, or until it waits. Then the next
   one that can go on has its turn, in a circle. */
#include "kernel.h"

static struct box *preferred;
static struct box *has_floats; /* the box whose numbers are in the processor */

void schedule_prefer(struct box *box)
{
    preferred = box;
}

void schedule_forget(const struct box *box)
{
    if (has_floats == box) {
        has_floats = 0;
    }
}

void schedule_tick(void)
{
    enum {
        TICKS_IN_SECOND = 100,
    };

    if (box_current) {
        box_current->used++;
    }
    for (uint32_t i = 0; i < boxes_used_count; i++) {
        struct box *box = boxes_used[i];

        box->has_tick = true;
        box->shared->ticks = kernel_ticks;
        if (kernel_ticks % TICKS_IN_SECOND == 0) {
            box->used_last = box->used;
            box->used = 0;
        }
    }
}

/* Can this box go on? One that waits can if anything has happened. */
static bool is_ready(struct box *box)
{
    if (box->state == BOX_WAITING && (box->has_tick || box->has_key || box->is_woken)) {
        box->state = BOX_READY;
    }
    return box->state == BOX_READY;
}

/* Returns null if they are all waiting. */
static struct box *choose(void)
{
    static uint32_t last;
    struct box *first = preferred;

    preferred = 0;
    if (first && is_ready(first)) {
        return first;
    }
    for (uint32_t i = 1; i <= boxes_used_count; i++) {
        const uint32_t number = (last + i) % boxes_used_count;

        if (is_ready(boxes_used[number])) {
            last = number;
            return boxes_used[number];
        }
    }
    return 0;
}

/* Interrupts a box for one thing that has happened, if it allows that. A box with no entry for
   interrupts only waits for them. */
static void deliver(struct box *box)
{
    box->is_woken = false;
    if (!box->has_tick && !box->has_key) {
        return;
    }
    if (box->image->interrupt == 0) {
        box->has_tick = false;
        box->has_key = false;
    } else if (box->shared->allowed == 0) {
        box->shared->is_held = 1;
    } else if (box->has_key) {
        box->has_key = false;
        box_interrupt(box, INTERRUPT_KEY, 0);
    } else {
        box->has_tick = false;
        box_interrupt(box, INTERRUPT_TIMER, 0);
    }
}

/* Has the processor work with this box's numbers. */
static void use_floats(struct box *box)
{
    if (has_floats == box) {
        return;
    }
    if (has_floats) {
        machine_keep_floats(&has_floats->floats);
    }
    machine_use_floats(&box->floats);
    has_floats = box;
}

/* Nothing can go on until the next interrupt. */
static void wait_for_interrupt(void)
{
    box_current = 0;
    space_use(0);
    machine_wait();
}

_Noreturn void schedule_go_on(void)
{
    for (;;) {
        struct box *box = choose();

        if (!box) {
            wait_for_interrupt();
            continue;
        }
        deliver(box);
        if (box->state == BOX_READY) {
            box_current = box;
            use_floats(box);
            space_use(&box->space);
            boot_resume(&box->registers);
        }
    }
}
