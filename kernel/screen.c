/* Puts windows on the screen. Anything that changes gives an area here. 50 times in a second those
   areas are drawn again, a row at a time: first what is behind, then the windows from the back to
   the front, and then the pointer. A row is only copied to the screen when it is finished, so
   nothing flickers. */
#include "desktop.h"

enum {
    MOST_AREAS = 24,
    DESK_COLOUR = 0x28405C,
    DESK_DOT = 0x34506E, /* a pattern of these, 16 apart */
    PATTERN = 16,
    LARGE_WIDTH = 2 * PICTURE_WIDTH,
    LARGE_LEFT = (SCREEN_WIDTH - LARGE_WIDTH) / 2,
};

static uint32_t *screen;
static struct area areas[MOST_AREAS];
static uint32_t area_count;
static bool is_large;

bool screen_start(void)
{
    screen = video_start();
    screen_all_changed();
    return screen != 0;
}

/* ---- What has changed ---- */

static int32_t limit(int32_t value, int32_t most)
{
    if (value < 0) {
        return 0;
    }
    return value < most ? value : most;
}

static void include(struct area *all, const struct area *more)
{
    all->left = more->left < all->left ? more->left : all->left;
    all->top = more->top < all->top ? more->top : all->top;
    all->right = more->right > all->right ? more->right : all->right;
    all->bottom = more->bottom > all->bottom ? more->bottom : all->bottom;
}

static bool touch(const struct area *a, const struct area *b)
{
    return a->left <= b->right && b->left <= a->right && a->top <= b->bottom && b->top <= a->bottom;
}

/* Areas that touch become one. If there are too many, the last becomes larger. That draws more than
   it needs to, but never less. */
void screen_changed(struct area area)
{
    area.left = limit(area.left, SCREEN_WIDTH);
    area.right = limit(area.right, SCREEN_WIDTH);
    area.top = limit(area.top, SCREEN_HEIGHT);
    area.bottom = limit(area.bottom, SCREEN_HEIGHT);
    if (area.left >= area.right || area.top >= area.bottom) {
        return;
    }
    for (uint32_t i = 0; i < area_count; i++) {
        if (touch(&areas[i], &area)) {
            include(&areas[i], &area);
            return;
        }
    }
    if (area_count == MOST_AREAS) {
        include(&areas[MOST_AREAS - 1], &area);
        return;
    }
    areas[area_count] = area;
    area_count++;
}

void screen_all_changed(void)
{
    const struct area all = {0, 0, SCREEN_WIDTH, SCREEN_HEIGHT};

    screen_changed(all);
}

/* ---- Drawing ---- */

static void draw_desk(int32_t y, int32_t from, int32_t to, uint32_t *row)
{
    for (int32_t x = from; x < to; x++) {
        row[x] = y % PATTERN == 0 && x % PATTERN == 0 ? DESK_DOT : DESK_COLOUR;
    }
}

/* The front window that covers all of a part of a row, as nothing behind that can be seen. If none
   does, returns the number of windows. */
static uint32_t first_to_draw(int32_t y, int32_t from, int32_t to)
{
    const struct window *window;
    uint32_t depth = 0;

    for (; (window = window_at_depth(depth)); depth++) {
        const struct area area = window_outside(window);

        if (y >= area.top && y < area.bottom && area.left <= from && area.right >= to) {
            return depth;
        }
    }
    return depth;
}

static void draw_window_row(const struct window *window, int32_t y, int32_t from, int32_t to,
                            uint32_t *row)
{
    const struct area area = window_outside(window);
    const int32_t start = area.left > from ? area.left : from;
    const int32_t end = area.right < to ? area.right : to;

    if (y >= area.top && y < area.bottom && start < end) {
        frame_draw_row(window, y, start, end, row);
        picture_draw_row(window, y, start, end, row);
    }
}

static void draw_row(int32_t y, int32_t from, int32_t to, uint32_t *row)
{
    uint32_t depth = first_to_draw(y, from, to);

    if (!window_at_depth(depth)) {
        draw_desk(y, from, to, row);
    }
    for (depth++; depth > 0; depth--) {
        const struct window *window = window_at_depth(depth - 1);

        if (window) {
            draw_window_row(window, y, from, to, row);
        }
    }
    tile_draw_row(y, from, to, row);
    if (window_dock()) {
        draw_window_row(window_dock(), y, from, to, row);
    }
    pointer_draw_row(y, from, to, row);
}

/* Draws a row of the front box's picture, with every dot twice as large each way. */
static void draw_large_row(const struct window *window, int32_t y, uint32_t *row)
{
    const uint8_t *dots = picture_line(window->box, (uint32_t)y / 2);
    const uint32_t *colours = picture_colours(window->box);

    clear_bytes(row, SCREEN_WIDTH * sizeof *row);
    for (uint32_t x = 0; x < LARGE_WIDTH; x++) {
        row[LARGE_LEFT + x] = colours[dots[x / 2]];
    }
}

void screen_refresh(void)
{
    static uint32_t row[SCREEN_WIDTH];

    if (is_large && area_count != 0) {
        for (int32_t y = 0; y < SCREEN_HEIGHT; y++) {
            draw_large_row(window_in_front(), y, row);
            copy_bytes(screen + (y * SCREEN_WIDTH), row, sizeof row);
        }
        area_count = 0;
    }
    for (uint32_t i = 0; i < area_count; i++) {
        const struct area *area = &areas[i];

        for (int32_t y = area->top; y < area->bottom; y++) {
            draw_row(y, area->left, area->right, row);
            copy_bytes(screen + (y * SCREEN_WIDTH) + area->left, row + area->left,
                       (uint32_t)(area->right - area->left) * sizeof *row);
        }
    }
    area_count = 0;
}

/* ---- One picture by itself ---- */

/* Only the pictures of a BBC Micro's size are shown in this way. If another window comes to the
   front, that is the end of it. */
bool screen_is_large(void)
{
    const struct window *front = window_in_front();

    if (is_large && (!front || !front->is_whole)) {
        is_large = false;
        screen_all_changed();
    }
    return is_large;
}

void screen_change_view(void)
{
    is_large = !is_large;
    (void)screen_is_large();
    screen_all_changed();
}
