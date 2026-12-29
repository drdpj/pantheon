/* A program that does everything it shouldn't, to see that the kernel and the other boxes don't
   mind. It keeps to one rule: it has a stack when it can be interrupted, as the kernel ends a box
   that hasn't. It makes calls with arguments that are often nonsense, and tries what only a kernel
   may do. rogue.py runs it in place of the monitor, and looks at its two counts. */
#include "rogue.h"
#include "../../shared/ask.h"
#include "../../windows/window.h"

_Noreturn void rogue_main(void); /* NOLINT(misc-use-internal-linkage) */

uint32_t rogue_exceptions; /* start.S adds to it */
static uint32_t rounds;

/* Any call but those that would end this program or take its stack away, or keep the discs from the
   others. start.S has its own ways to end an interrupt. */
static void make_call(void)
{
    const uint32_t number = random_below(20) == 0 ? random_odd() : random_below(CALL_COUNT + 4);

    if (number == CALL_STOP || number == CALL_DISC_LOCK || number == CALL_LOG ||
        number == CALL_END_INTERRUPT) {
        return;
    }
    (void)ask(number, random_odd(), random_odd(), random_odd(), random_odd());
}

/* The kernel has to use this too, so it must not believe it. */
static void spoil_shared(void)
{
    volatile uint32_t *words = (volatile uint32_t *)shared_page();

    words[random_below(sizeof(struct shared) / sizeof *words)] = random_odd();
}

static void use_memory(void)
{
    volatile uint32_t *place = (volatile uint32_t *)(uintptr_t)random_odd();

    if (random_below(2) == 0) {
        *place = rounds;
    } else {
        (void)*place;
    }
}

static void use_privilege(void)
{
    rogue_tricks[random_below(ROGUE_TRICK_COUNT)]();
}

/* Windows that are really there, of any size, and drawn in as if they were larger. */
static void use_windows(void)
{
    static struct window_description description = {.title = "Rogue"};
    const window_t window = (window_t)random_below(WINDOW_MOST);
    const struct window_area area = {
        (int32_t)random_odd(),
        (int32_t)random_below(900),
        random_below(1300),
        random_odd(),
    };
    struct window_picture picture;

    description.width = random_below(700);
    description.height = random_below(700);
    description.format = random_below(3);
    description.flags = random_below(8);
    description.title[random_below(WINDOW_TITLE_SIZE)] = (char)random_below(256);
    switch (random_below(6)) {
    case 0:
        (void)window_open(&description);
        break;
    case 1:
        (void)window_close(window);
        break;
    case 2:
        (void)window_accept_size(window, random_below(1400), random_below(1100));
        break;
    case 3:
        (void)window_choose(window);
        break;
    case 4:
        (void)window_changed(window, random_below(2) == 0 ? &area : 0);
        break;
    default:
        if (window_picture(window, &picture) == 0) {
            ((volatile uint32_t *)picture.dots)[random_below(1u << 20)] = random_odd();
        }
        break;
    }
}

static void do_something_bad(void)
{
    switch (random_below(8)) {
    case 0:
        spoil_shared();
        break;
    case 1:
        use_memory();
        break;
    case 2:
        use_privilege();
        break;
    case 3:
        use_windows();
        break;
    default:
        make_call();
        break;
    }
}

/* start.S comes here again after each exception. */
void rogue_main(void)
{
    for (;;) {
        rounds++;
        shared_page()->allowed = random_below(2);
        do_something_bad();
        /* The test looks at these. */
        shared_page()->cursor_x = rounds;
        shared_page()->cursor_y = rogue_exceptions;
    }
}
