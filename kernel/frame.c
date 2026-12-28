/* The frames around windows: an edge, and a title above the picture. The front window's title is
   in another colour, as that is where typing goes. */
#include "desktop.h"

enum {
    EDGE_COLOUR = 0x0C1018,
    FRONT_COLOUR = 0xFFC040,
    FRONT_INK = 0x201800,
    OTHER_COLOUR = 0x445068,
    OTHER_INK = 0xC8D0E0,
    CLOSE_COLOUR = 0xD04030,
    CLOSE_INK = 0xFFFFFF,
    TITLE_LEFT = 8,
    CLOSE_SIZE = FRAME_TITLE,
};

/* Where the close button begins, from the left of the picture. */
static int32_t close_left(const struct window *window)
{
    return (int32_t)window->width - CLOSE_SIZE;
}

static bool can(const struct window *window, uint32_t flag)
{
    return (window->flags & flag) != 0;
}

enum frame_part frame_part_at(const struct window *window, int32_t x, int32_t y)
{
    const int32_t across = x - window->left;
    const int32_t down = y - window->top;
    const int32_t width = (int32_t)window->width;
    const int32_t height = (int32_t)window->height;

    /* The corner includes the edge there, as people try to pull that. */
    if (can(window, WINDOW_CAN_RESIZE) && across >= width - FRAME_CORNER &&
        down >= height - FRAME_CORNER) {
        return PART_CORNER;
    }
    if (across < 0 || across >= width || down < -FRAME_TITLE || down >= height) {
        return PART_EDGE;
    }
    if (down >= 0) {
        return PART_PICTURE;
    }
    return can(window, WINDOW_CAN_CLOSE) && across >= close_left(window) ? PART_CLOSE : PART_TITLE;
}

/* ---- Drawing ---- */

/* The colour of a dot of the title. "down" is from its top. */
static uint32_t title_dot(const struct window *window, bool is_front, int32_t across, int32_t down)
{
    const int32_t margin = (FRAME_TITLE - CHARACTER_HEIGHT) / 2;
    const int32_t in_text = across - TITLE_LEFT;
    const int32_t line = down - margin;
    const uint32_t paper = is_front ? FRONT_COLOUR : OTHER_COLOUR;
    const bool is_line = line >= 0 && line < CHARACTER_HEIGHT;

    if (can(window, WINDOW_CAN_CLOSE) && across >= close_left(window)) {
        const int32_t in_button =
            across - close_left(window) - ((CLOSE_SIZE - CHARACTER_WIDTH) / 2);
        const bool is_ink = is_line && in_button >= 0 && in_button < CHARACTER_WIDTH &&
                            shape_has_ink('x', (uint32_t)in_button, (uint32_t)line);

        return is_ink ? CLOSE_INK : CLOSE_COLOUR;
    }
    if (!is_line || in_text < 0 || in_text / CHARACTER_WIDTH >= WINDOW_TITLE_SIZE) {
        return paper;
    }
    if (!shape_has_ink(window->title[in_text / CHARACTER_WIDTH],
                       (uint32_t)in_text % CHARACTER_WIDTH, (uint32_t)line)) {
        return paper;
    }
    return is_front ? FRONT_INK : OTHER_INK;
}

/* Draws the part of an edge that is in the area. The edge begins at "start", and is "width" long.
 */
static void draw_edge(uint32_t *row, int32_t start, int32_t width, const struct area *area)
{
    const int32_t end = start + width < area->right ? start + width : area->right;

    for (int32_t x = start > area->left ? start : area->left; x < end; x++) {
        row[x] = EDGE_COLOUR;
    }
}

void frame_draw_row(const struct window *window, int32_t y, int32_t from, int32_t to, uint32_t *row)
{
    const struct area wanted = {.left = from, .right = to};
    const int32_t left = window->left;
    const int32_t right = left + (int32_t)window->width;
    const int32_t down = y - (window->top - FRAME_TITLE);
    const bool is_front = window == window_in_front();

    if (down < 0 || y >= window->top + (int32_t)window->height) {
        draw_edge(row, from, to - from, &wanted);
        return;
    }
    draw_edge(row, left - FRAME_EDGE, FRAME_EDGE, &wanted);
    draw_edge(row, right, FRAME_EDGE, &wanted);
    for (int32_t x = from; down < FRAME_TITLE && x < to; x++) {
        if (x >= left && x < right) {
            row[x] = title_dot(window, is_front, x - left, down);
        }
    }
}
