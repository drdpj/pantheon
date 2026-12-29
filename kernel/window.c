/* The windows that there are, and which is in front of which. */
#include "desktop.h"

enum {
    WHOLE = WINDOW_MOST, /* the place for the picture in struct shared, after the box's own */
    PLACES = WINDOW_MOST + 1,
    STEP = 28, /* from one new window of a box to the next */
};

static struct window windows[MOST_BOXES][PLACES];

/* From the front to the back. */
static struct window *order[MOST_BOXES * PLACES];
static uint32_t count;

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

struct window *window_at_depth(uint32_t depth)
{
    return depth < count ? order[depth] : 0;
}

struct window *window_in_front(void)
{
    return window_at_depth(0);
}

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

struct window *window_covering(int32_t x, int32_t y)
{
    for (uint32_t i = 0; i < count; i++) {
        const struct area area = window_outside(order[i]);

        if (x >= area.left && x < area.right && y >= area.top && y < area.bottom) {
            return order[i];
        }
    }
    return 0;
}

struct area window_outside(const struct window *window)
{
    const struct area area = {
        .left = window->left - FRAME_EDGE,
        .top = window->top - FRAME_TITLE - FRAME_EDGE,
        .right = window->left + (int32_t)window->width + FRAME_EDGE,
        .bottom = window->top + (int32_t)window->height + FRAME_EDGE,
    };

    return area;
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

/* ---- The order ---- */

/* The keyboard goes from one window to another. Either can be null. */
static void move_keyboard(const struct window *from, const struct window *to)
{
    struct window_event event = {.kind = WINDOW_CHOSEN};

    if (from == to) {
        return;
    }
    if (from) {
        front_release_keys(from->box);
        events_add(from, event, true);
        window_redraw(from);
    }
    if (to) {
        event.is.chosen.has_keyboard = 1;
        events_add(to, event, true);
        window_redraw(to);
    }
    sound_play_for(to ? to->box : 0);
}

/* Takes a window out of the order. */
static void take_out(const struct window *window)
{
    uint32_t to = 0;

    for (uint32_t i = 0; i < count; i++) {
        if (order[i] != window) {
            order[to] = order[i];
            to++;
        }
    }
    count = to;
}

static void put_in(struct window *window, uint32_t depth)
{
    for (uint32_t i = count; i > depth; i--) {
        order[i] = order[i - 1];
    }
    order[depth] = window;
    count++;
}

void window_bring_to_front(struct window *window)
{
    const struct window *old = window_in_front();

    take_out(window);
    put_in(window, 0);
    move_keyboard(old, window);
}

void window_choose_box(const struct box *box)
{
    for (uint32_t i = 0; i < count; i++) {
        if (order[i]->box == box) {
            window_bring_to_front(order[i]);
            return;
        }
    }
}

void window_choose_next(void)
{
    if (count != 0) {
        window_bring_to_front(order[count - 1]);
    }
}

/* ---- Showing and hiding ---- */

/* A new window only goes to the front if its box is there already, or nothing is. Otherwise it
   would take what is being typed to another. */
void window_show(struct window *window)
{
    const struct window *front = window_in_front();

    if (window->is_shown) {
        return;
    }
    window->is_shown = true;
    if (!front || front->box == window->box) {
        put_in(window, 0);
        move_keyboard(front, window);
    } else {
        put_in(window, 1);
    }
    window_redraw(window);
}

void window_hide(struct window *window)
{
    window_redraw(window);
    window->is_shown = false;
    window->is_open = false;
    pointer_forget(window);
    events_forget_window(window);
    const bool was_in_front = window == window_in_front();
    take_out(window);
    if (was_in_front) {
        move_keyboard(0, window_in_front());
    }
}

/* ---- Where they are ---- */

/* Some of the title must stay on the screen, or the window could never be moved again. */
void window_move(struct window *window, int32_t left, int32_t top)
{
    const int32_t least = FRAME_TITLE * 2;
    const int32_t leftmost = least - (int32_t)window->width;

    window_redraw(window);
    window->left = left < leftmost ? leftmost : left;
    if (window->left > SCREEN_WIDTH - least) {
        window->left = SCREEN_WIDTH - least;
    }
    window->top = top < FRAME_TITLE ? FRAME_TITLE : top;
    if (window->top > SCREEN_HEIGHT) {
        window->top = SCREEN_HEIGHT;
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
        {.left = 890, .top = 580}, {.left = 1100, .top = 180},
    };
    const uint32_t count_of_places = sizeof places / sizeof *places;
    const uint32_t box = (uint32_t)(window->box - boxes);
    const struct window_area *place = &places[box % count_of_places];
    const int32_t step = (int32_t)window->number * STEP;

    window_move(window, place->left + step, place->top + step);
}

/* ---- The pictures that the kernel looks after ---- */

/* Shows the picture in struct shared. */
static void show_whole(struct box *box)
{
    static const struct window_area places[MOST_BOXES] = {
        {.left = 10, .top = 30},   {.left = 670, .top = 30},   {.left = 230, .top = 490},
        {.left = 900, .top = 560}, {.left = 1000, .top = 200},
    };
    const uint32_t number = (uint32_t)(box - boxes);
    struct window *window = &windows[number][WHOLE];

    window->is_open = true;
    window->is_whole = true;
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

    if (box->image->has_picture != 0) {
        show_whole(box);
    } else if (whole->is_open) {
        window_hide(whole);
    }
}

void window_stop_box(struct box *box)
{
    const struct window *front = window_in_front();
    const bool was_in_front = front && front->box == box;

    show_whole(box);
    if (was_in_front) {
        window_bring_to_front(&windows[box - boxes][WHOLE]);
    }
    for (uint32_t i = 0; i < WINDOW_MOST; i++) {
        if (windows[box - boxes][i].is_open) {
            window_hide(&windows[box - boxes][i]);
        }
    }
    events_forget(box);
}
