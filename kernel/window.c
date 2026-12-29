/* The windows that there are, and where. window_order.c has which is in front of which. */
#include "desktop.h"

enum {
    WHOLE = WINDOW_MOST, /* the place for the picture in struct shared, after the box's own */
    PLACES = WINDOW_MOST + 1,
    STEP = 28, /* from one new window of a box to the next */
};

static struct window windows[MOST_BOXES][PLACES];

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
    struct window *window = &windows[box - boxes][number];

    clear_bytes(window, sizeof *window);
    window->is_open = true;
    window->box = box;
    window->number = number;
    return window;
}

struct window *window_find(struct box *box, uint32_t number)
{
    struct window *window = &windows[box - boxes][number < WINDOW_MOST ? number : 0];

    return number < WINDOW_MOST && window->is_open ? window : 0;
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
    return BOX_WINDOWS + (window->number * WINDOW_ROOM);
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
    const int32_t step = (int32_t)window->number * STEP;

    window_move(window, place->left + step, place->top + step);
}

/* ---- The pictures that the kernel looks after ---- */

/* Shows the picture in struct shared. */
static void show_whole(struct box *box)
{
    static const struct window_area places[MOST_BOXES] = {
        {.left = 10, .top = 30},   {.left = 670, .top = 30},  {.left = 230, .top = 490},
        {.left = 860, .top = 460}, {.left = 120, .top = 120}, {.left = 420, .top = 200},
        {.left = 540, .top = 330}, {.left = 780, .top = 100},
    };
    const uint32_t number = (uint32_t)(box - boxes);
    struct window *window = &windows[number][WHOLE];

    window->is_open = true;
    window->is_whole = true;
    window->flags = WINDOW_CAN_CLOSE;
    window->box = box;
    window->number = WHOLE;
    window->width = PICTURE_WIDTH;
    window->height = PICTURE_HEIGHT_SHOWN;
    window->picture_width = window->width;
    window->picture_height = window->height;
    window->dot_bytes = 1;
    if (window->top == 0) { /* it stays where the user has moved it */
        window->left = places[number].left;
        window->top = places[number].top;
    }
    copy_text(window->title, box->name, sizeof window->title);
    window_show(window);
}

/* A program's own windows come when it opens them. */
void window_start_box(struct box *box)
{
    struct window *whole = &windows[box - boxes][WHOLE];

    if (box->has_picture) {
        show_whole(box);
    } else if (whole->is_open) {
        window_hide(whole);
    }
}

/* If the box isn't free, its picture is shown, as that says why it stopped. */
void window_stop_box(struct box *box)
{
    struct window *whole = &windows[box - boxes][WHOLE];
    const struct window *front = window_in_front();
    const bool was_in_front = front && front->box == box;

    if (box->state != BOX_FREE && box->program != PROGRAM_DESK) {
        show_whole(box);
        if (was_in_front && whole->is_shown) {
            window_bring_to_front(whole);
        }
    } else if (whole->is_open) {
        window_hide(whole);
    }
    for (uint32_t i = 0; i < WINDOW_MOST; i++) {
        if (windows[box - boxes][i].is_open) {
            window_hide(&windows[box - boxes][i]);
        }
    }
    events_forget(box);
}
