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
    BUTTON_SIZE = FRAME_TITLE,
    SIGN_SIZE = 10, /* what is on a button */
};

static bool can(const struct window *window, uint32_t flag)
{
    return (window->flags & flag) != 0;
}

/* The buttons, from the right: close, as large as possible, and small. Not every window has the
   first two. Returns which part is at a place in the title, and how far that is from the button's
   left. */
static enum frame_part button_at(const struct window *window, int32_t across, int32_t *in_button)
{
    const enum frame_part parts[] = {
        can(window, WINDOW_CAN_CLOSE) ? PART_CLOSE : PART_TITLE,
        can(window, WINDOW_CAN_RESIZE) ? PART_FULL : PART_TITLE,
        PART_SMALL,
    };

    int32_t left = (int32_t)window->width;

    for (uint32_t i = 0; i < sizeof parts / sizeof *parts; i++) {
        if (parts[i] == PART_TITLE) {
            continue;
        }
        left -= BUTTON_SIZE;
        if (across >= left) {
            *in_button = across - left;
            return parts[i];
        }
    }
    return PART_TITLE;
}

enum frame_part frame_part_at(const struct window *window, int32_t x, int32_t y)
{
    const int32_t across = x - window->left;
    const int32_t down = y - window->top;
    const int32_t width = (int32_t)window->width;
    const int32_t height = (int32_t)window->height;
    int32_t in_button = 0;

    if (can(window, WINDOW_IS_DOCK)) {
        return PART_PICTURE;
    }
    /* The corner includes the edge there, as people try to pull that. */
    if (can(window, WINDOW_CAN_RESIZE) && across >= width - FRAME_CORNER &&
        down >= height - FRAME_CORNER) {
        return PART_CORNER;
    }
    if (across < 0 || across >= width || down < -FRAME_TITLE || down >= height) {
        return PART_EDGE;
    }
    return down >= 0 ? PART_PICTURE : button_at(window, across, &in_button);
}

/* ---- Drawing ---- */

/* Is there ink here on a button? */
static bool is_sign(enum frame_part part, int32_t across, int32_t down)
{
    const int32_t x = across - ((BUTTON_SIZE - SIGN_SIZE) / 2);
    const int32_t y = down - ((FRAME_TITLE - SIGN_SIZE) / 2);
    const int32_t last = SIGN_SIZE - 1;

    if (x < 0 || x > last || y < 0 || y > last) {
        return false;
    }
    if (part == PART_CLOSE) {
        return x == y || x == last - y || x == y + 1 || x + 1 == last - y;
    }
    if (part == PART_FULL) {
        return x == 0 || x == last || y <= 1 || y == last;
    }
    return y >= last - 1;
}

/* The colour of a dot of the title. "down" is from its top. */
static uint32_t title_dot(const struct window *window, bool is_front, int32_t across, int32_t down)
{
    const int32_t margin = (FRAME_TITLE - CHARACTER_HEIGHT) / 2;
    const int32_t in_text = across - TITLE_LEFT;
    const int32_t line = down - margin;
    const uint32_t paper = is_front ? FRONT_COLOUR : OTHER_COLOUR;
    const uint32_t ink = is_front ? FRONT_INK : OTHER_INK;
    int32_t in_button = 0;
    const enum frame_part part = button_at(window, across, &in_button);

    if (part == PART_CLOSE) {
        return is_sign(part, in_button, down) ? CLOSE_INK : CLOSE_COLOUR;
    }
    if (part != PART_TITLE) {
        return is_sign(part, in_button, down) ? ink : paper;
    }
    if (line < 0 || line >= CHARACTER_HEIGHT || in_text < 0 ||
        in_text / CHARACTER_WIDTH >= WINDOW_TITLE_SIZE) {
        return paper;
    }
    return shape_has_ink(window->title[in_text / CHARACTER_WIDTH],
                         (uint32_t)in_text % CHARACTER_WIDTH, (uint32_t)line)
               ? ink
               : paper;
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

    if (can(window, WINDOW_IS_DOCK)) {
        return;
    }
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
