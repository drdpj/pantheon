/* The windows that there are, and where. window_order.c has which is in front of which. */
#include "desktop.h"

enum {
    WHOLE = WINDOW_MOST, /* the place for the Panos screen, after the box's own */
    PLACES = WINDOW_MOST + 1,
    MANY_STEP = 12, /* from the place for one box to that for another */
    STEP = 28,      /* from one new window of a box to the next */
};

/* Each is a page, or null if there never was one. It stays until the box is free, so a Panos screen
   that starts again is where the user had moved it. */
static struct window *windows[MOST_BOXES][PLACES];
_Static_assert(sizeof(struct window) <= PAGE_SIZE, "a window is in one page");

void copy_text(char *to, const char *from, uint32_t size)
{
    uint32_t length = 0;

    while (length < size - 1 && from[length]) {
        to[length] = from[length];
        length++;
    }
    clear_bytes(to + length, size - length);
}

/* ---- Finding them ---- */

struct window *window_make(struct box *box, uint32_t number)
{
    struct window **place = &windows[box - boxes][number];

    *place = *place ? *place : memory_take();
    if (*place) {
        clear_bytes(*place, sizeof **place);
        (*place)->is_open = true;
        (*place)->box = box;
        (*place)->number = number;
    }
    return *place;
}

struct window *window_find(struct box *box, uint32_t number)
{
    struct window *window = number < WINDOW_MOST ? windows[box - boxes][number] : 0;

    return window && window->is_open ? window : 0;
}

void window_forget_box(const struct box *box)
{
    for (uint32_t i = 0; i < PLACES; i++) {
        struct window **place = &windows[box - boxes][i];

        if (*place) {
            memory_give_back(*place);
            *place = 0;
        }
    }
}

bool is_same_text(const char *a, const char *b)
{
    while (*a && *a == *b) {
        a++;
        b++;
    }
    return *a == *b;
}

struct area window_outside(const struct window *window)
{
    const struct area inside = {
        .left = window->left,
        .top = window->top,
        .right = window->left + (int32_t)window->width,
        .bottom = window->top + (int32_t)window->height,
    };
    const struct area area = {
        .left = window->left - FRAME_EDGE,
        .top = window->top - FRAME_TITLE - FRAME_EDGE,
        .right = window->left + (int32_t)window->width + FRAME_EDGE,
        .bottom = window->top + (int32_t)window->height + FRAME_EDGE,
    };

    return (window->flags & WINDOW_IS_DOCK) != 0 ? inside : area;
}

void window_redraw(const struct window *window)
{
    if (window->is_shown) {
        screen_changed(window_outside(window));
    }
}

uint32_t window_picture_address(const struct window *window)
{
    return window->is_whole ? BOX_PICTURE : BOX_WINDOWS + (window->number * WINDOW_ROOM);
}

/* The rows begin at multiples of 16 bytes. */
uint32_t window_row_bytes(uint32_t width, uint32_t dot_bytes)
{
    return ((width * dot_bytes) + 15) & ~(uint32_t)15;
}

/* ---- Where they are ---- */

/* Some of the title must stay where it can be seen, and not under the dock or the tiles, or the
   window could never be moved again. */
void window_move(struct window *window, int32_t left, int32_t top)
{
    const int32_t least = FRAME_TITLE * 2;
    const int32_t leftmost = least - (int32_t)window->width;
    const int32_t rightmost = SCREEN_WIDTH - DOCK_WIDTH - least;
    const int32_t lowest = SCREEN_HEIGHT - TILES_HEIGHT;

    window_redraw(window);
    window->left = left < leftmost ? leftmost : left;
    if (window->left > rightmost) {
        window->left = rightmost;
    }
    window->top = top < FRAME_TITLE ? FRAME_TITLE : top;
    if (window->top > lowest) {
        window->top = lowest;
    }
    window_redraw(window);
}

void window_stretch(struct window *window, uint32_t width, uint32_t height)
{
    window_redraw(window);
    window->width = width;
    window->height = height;
    window_redraw(window);
}

/* Finds a place for a program's window. It depends only on the box and the number of the window, so
   a program is in the same place each time. The first ones hide little of what is there from the
   start. */
void window_place(struct window *window)
{
    static const struct window_area places[] = {
        {.left = 60, .top = 600},  {.left = 420, .top = 120},  {.left = 240, .top = 300},
        {.left = 890, .top = 540}, {.left = 1040, .top = 180}, {.left = 160, .top = 140},
        {.left = 300, .top = 200},
    };
    const uint32_t count_of_places = sizeof places / sizeof *places;
    const uint32_t box = (uint32_t)(window->box - boxes);

    if ((window->flags & WINDOW_IS_DOCK) != 0) {
        window->left = SCREEN_WIDTH - (int32_t)window->width;
        window->top = 0;
        return;
    }
    const struct window_area *place = &places[box % count_of_places];
    const int32_t step =
        ((int32_t)window->number * STEP) + ((int32_t)(box / count_of_places) * MANY_STEP);

    window_move(window, place->left + step, place->top + step);
}

/* ---- The Panos screen ---- */

static void place_whole(struct window *window)
{
    static const struct window_area places[] = {
        {.left = 10, .top = 30},   {.left = 670, .top = 30},  {.left = 230, .top = 490},
        {.left = 860, .top = 460}, {.left = 120, .top = 120}, {.left = 420, .top = 200},
        {.left = 540, .top = 330}, {.left = 780, .top = 100},
    };
    const uint32_t count = sizeof places / sizeof *places;
    const uint32_t box = (uint32_t)(window->box - boxes);
    const int32_t step = (int32_t)(box / count) * MANY_STEP;

    window_move(window, places[box % count].left + step, places[box % count].top + step);
}

static bool show_whole(struct box *box)
{
    struct window *window = windows[box - boxes][WHOLE];

    if (!window) {
        window = window_make(box, WHOLE);
        if (!window) {
            return false;
        }
        window->is_whole = true;
        window->flags = WINDOW_CAN_CLOSE;
        window->width = PICTURE_WIDTH;
        window->height = PICTURE_HEIGHT_SHOWN;
        window->picture_width = window->width;
        window->picture_height = window->height;
        window->dot_bytes = 1;
        place_whole(window);
    }
    window->is_open = true;
    copy_text(window->title, box->name, sizeof window->title);
    window_show(window);
    /* If it was there already, something else is on it now. */
    window_redraw(window);
    tile_changed(window);
    return true;
}

static void hide(struct window *window)
{
    if (window && window->is_open) {
        window_hide(window);
    }
}

/* A program's own windows come when it opens them. */
bool window_start_box(struct box *box)
{
    if (box->has_screen) {
        return picture_begin(box) && show_whole(box);
    }
    hide(windows[box - boxes][WHOLE]);
    return true;
}

bool window_stop_box(struct box *box)
{
    const struct window *front = window_in_front();
    const bool was_in_front = front && front->box == box;
    bool result = true;

    if (box->state == BOX_FREE) {
        hide(windows[box - boxes][WHOLE]);
    } else if (box->program != PROGRAM_DESK) {
        result = show_whole(box);
        if (result && was_in_front && windows[box - boxes][WHOLE]->is_shown) {
            window_bring_to_front(windows[box - boxes][WHOLE]);
        }
    }
    for (uint32_t i = 0; i < WINDOW_MOST; i++) {
        hide(windows[box - boxes][i]);
    }
    events_forget(box);
    return result;
}
