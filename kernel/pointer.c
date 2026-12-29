/* The pointer, and what the user does with it: choosing a window, moving it by its title, pulling
   its corner, and closing it. Anything else is for the program whose picture it is over. */
#include "desktop.h"

enum {
    POINTER_WIDTH = 12,
    POINTER_HEIGHT = 19,
    POINTER_INK = 0xFFFFFF,
    POINTER_EDGE = 0x000000,
};

/* What moving the pointer does while a button is down. */
enum holding {
    HOLDS_NOTHING,
    HOLDS_TITLE,
    HOLDS_CORNER,
    HOLDS_PICTURE,
};

static int32_t at_x = SCREEN_WIDTH / 2;
static int32_t at_y = SCREEN_HEIGHT / 2;
static uint32_t buttons_down;
static enum holding holding;
static struct window *held;
/* Where the pointer was in the window when the button went down: from its corner at the top left,
   or for HOLDS_CORNER from the one at the bottom right. */
static int32_t held_x;
static int32_t held_y;

/* ---- Drawing ---- */

static struct area pointer_area(void)
{
    const struct area area = {at_x, at_y, at_x + POINTER_WIDTH, at_y + POINTER_HEIGHT};

    return area;
}

void pointer_draw_row(int32_t y, int32_t from, int32_t to, uint32_t *row)
{
    /* An arrow: '#' is its edge, and '.' the inside. */
    static const char shape[POINTER_HEIGHT][POINTER_WIDTH + 1] = {
        "#           ", "##          ", "#.#         ", "#..#        ", "#...#       ",
        "#....#      ", "#.....#     ", "#......#    ", "#.......#   ", "#........#  ",
        "#.........# ", "#......#####", "#...#..#    ", "#..# #..#   ", "#.#  #..#   ",
        "##    #..#  ", "#     #..#  ", "       #..# ", "        ##  ",
    };
    const int32_t down = y - at_y;

    if (down < 0 || down >= POINTER_HEIGHT) {
        return;
    }
    for (int32_t i = 0; i < POINTER_WIDTH; i++) {
        const char c = shape[down][i];

        if (c != ' ' && at_x + i >= from && at_x + i < to) {
            row[at_x + i] = c == '#' ? POINTER_EDGE : POINTER_INK;
        }
    }
}

/* ---- What it does ---- */

static void tell(const struct window *window, bool matters)
{
    const struct window_event event = {
        .kind = WINDOW_POINTER,
        .is.pointer = {at_x - window->left, at_y - window->top, buttons_down},
    };

    events_add(window, event, matters);
}

static uint32_t between(int32_t value, int32_t least, int32_t most)
{
    if (value < least) {
        return (uint32_t)least;
    }
    return (uint32_t)(value < most ? value : most);
}

/* The pointer has moved while something is held. */
static void pull(void)
{
    if (holding == HOLDS_TITLE) {
        window_move(held, at_x - held_x, at_y - held_y);
    } else if (holding == HOLDS_CORNER) {
        window_stretch(held, between(at_x - held_x - held->left, WINDOW_SMALLEST, WINDOW_WIDEST),
                       between(at_y - held_y - held->top, WINDOW_SMALLEST, WINDOW_HIGHEST));
    } else {
        tell(held, false);
    }
}

static void hold(struct window *window, enum holding what)
{
    held = window;
    holding = what;
    held_x = at_x - window->left - (what == HOLDS_CORNER ? (int32_t)window->width : 0);
    held_y = at_y - window->top - (what == HOLDS_CORNER ? (int32_t)window->height : 0);
}

/* The first button has gone down. */
static void press(void)
{
    const struct window_event closing = {.kind = WINDOW_CLOSING};
    struct window *tile = tile_at(at_x, at_y);
    struct window *window = window_covering(at_x, at_y);

    if (tile) {
        window_bring_back(tile);
        return;
    }
    if (!window) {
        return;
    }
    if (window != window_dock()) {
        window_bring_to_front(window);
    }
    switch (frame_part_at(window, at_x, at_y)) {
    case PART_PICTURE:
        hold(window, HOLDS_PICTURE);
        tell(window, true);
        break;
    case PART_TITLE:
        hold(window, HOLDS_TITLE);
        break;
    case PART_CORNER:
        hold(window, HOLDS_CORNER);
        break;
    case PART_CLOSE:
        if (window->is_whole) {
            box_close(window->box); /* Panos doesn't know that it has a window */
        } else {
            events_add(window, closing, true);
        }
        break;
    case PART_SMALL:
        window_make_small(window);
        break;
    case PART_FULL:
        window_make_full(window);
        break;
    case PART_EDGE:
        break;
    }
}

/* The last button has been let go. */
static void let_go(void)
{
    const struct window_event sized = {
        .kind = WINDOW_SIZED,
        .is.size = {held->width, held->height},
    };

    if (holding == HOLDS_CORNER) {
        events_add(held, sized, true);
    } else if (holding == HOLDS_PICTURE) {
        tell(held, true);
    }
    holding = HOLDS_NOTHING;
    held = 0;
}

void pointer_forget(const struct window *window)
{
    if (held == window) {
        holding = HOLDS_NOTHING;
        held = 0;
    }
}

/* ---- The mouse ---- */

/* Nothing is held, and no button has changed. */
static void move_over(void)
{
    const struct window *window = window_covering(at_x, at_y);

    if (window && frame_part_at(window, at_x, at_y) == PART_PICTURE) {
        tell(window, false);
    }
}

void pointer_set(int32_t x, int32_t y, uint32_t buttons)
{
    const uint32_t before = buttons_down;

    if (screen_is_large()) {
        return; /* there is no pointer then */
    }
    screen_changed(pointer_area());
    at_x = (int32_t)between(x, 0, SCREEN_WIDTH - 1);
    at_y = (int32_t)between(y, 0, SCREEN_HEIGHT - 1);
    buttons_down = buttons;
    screen_changed(pointer_area());
    if (before == 0 && buttons != 0) {
        press();
    } else if (held && buttons == 0) {
        pull();
        let_go();
    } else if (held && buttons != before && holding == HOLDS_PICTURE) {
        tell(held, true);
    } else if (held) {
        pull();
    } else {
        move_over();
    }
}

void pointer_move(int32_t across, int32_t down, uint32_t buttons)
{
    pointer_set(at_x + across, at_y + down, buttons);
}
