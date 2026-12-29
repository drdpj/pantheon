/* What is inside the frames. For a program's own window that is the memory that the program draws
   in. A box with Panos draws as a BBC Micro does, whenever it likes, and never says what it has
   changed. So 25 times in a second this looks for that, and keeps a copy to draw from. */
#include "desktop.h"

enum {
    WORDS_IN_LINE = PICTURE_WIDTH / 4,
    EMPTY_COLOUR = 0x303848, /* where a window is larger than its picture */
    GRIP_COLOUR = 0x8090A8,
    PAPER = 0,
    INK = 1,
    PAPER_COLOUR = 0x400000,
    INK_COLOUR = 0xFFFFFF,
};

static struct {
    uint32_t colours[COLOUR_COUNT];
    uint32_t lines[PICTURE_HEIGHT_SHOWN][WORDS_IN_LINE];
} copies[MOST_BOXES];

const uint8_t *picture_line(const struct box *box, uint32_t y)
{
    return (const uint8_t *)copies[box - boxes].lines[y];
}

const uint32_t *picture_colours(const struct box *box)
{
    return copies[box - boxes].colours;
}

/* ---- Drawing ---- */

static int32_t smaller(int32_t a, int32_t b)
{
    return a < b ? a : b;
}

/* Draws dots that are in one page of a box, or in a copy. */
static void draw_dots(const struct window *window, const uint8_t *from, uint32_t count,
                      uint32_t *to)
{
    const uint32_t *colours = window->is_whole ? picture_colours(window->box) : window->colours;

    if (window->dot_bytes == 4) {
        copy_bytes(to, from, count * 4);
        return;
    }
    for (uint32_t i = 0; i < count; i++) {
        to[i] = colours[from[i]];
    }
}

/* Draws dots of a program's own picture. Its pages can be anywhere in the PC's memory. */
static void draw_own(const struct window *window, uint32_t x, uint32_t y, uint32_t count,
                     uint32_t *to)
{
    uint32_t address = window_picture_address(window) + (x * window->dot_bytes) +
                       (y * window_row_bytes(window->picture_width, window->dot_bytes));

    while (count != 0) {
        const uint32_t in_page = (PAGE_SIZE - (address % PAGE_SIZE)) / window->dot_bytes;
        const uint32_t some = count < in_page ? count : in_page;
        const uint8_t *from = space_find(&window->box->space, address);

        if (from) {
            draw_dots(window, from, some, to);
        }
        address += some * window->dot_bytes;
        to += some;
        count -= some;
    }
}

uint32_t picture_dot(const struct window *window, uint32_t x, uint32_t y)
{
    uint32_t dot = EMPTY_COLOUR;

    if (window->is_whole) {
        draw_dots(window, picture_line(window->box, y) + x, 1, &dot);
    } else {
        draw_own(window, x, y, 1, &dot);
    }
    return dot;
}

/* Three lines in the corner say that it can be pulled. */
static void draw_grip(const struct window *window, int32_t down, int32_t from, int32_t to,
                      uint32_t *row)
{
    const int32_t from_bottom = (int32_t)window->height - 1 - down;

    for (int32_t x = from; x < to; x++) {
        const int32_t sum = window->left + (int32_t)window->width - 1 - x + from_bottom;

        if (sum < FRAME_CORNER && sum % 4 == 2) {
            row[x] = GRIP_COLOUR;
        }
    }
}

void picture_draw_row(const struct window *window, int32_t y, int32_t from, int32_t to,
                      uint32_t *row)
{
    const int32_t down = y - window->top;
    const int32_t start = from > window->left ? from : window->left;
    const int32_t end = smaller(to, window->left + (int32_t)window->width);
    int32_t drawn = start;

    if (down < 0 || down >= (int32_t)window->height || start >= end) {
        return;
    }
    if (down < (int32_t)window->picture_height) {
        const uint32_t x = (uint32_t)(start - window->left);

        drawn = smaller(end, window->left + (int32_t)window->picture_width);
        if (drawn <= start) {
            drawn = start;
        } else if (window->is_whole) {
            draw_dots(window, picture_line(window->box, (uint32_t)down) + x,
                      (uint32_t)(drawn - start), row + start);
        } else {
            draw_own(window, x, (uint32_t)down, (uint32_t)(drawn - start), row + start);
        }
    }
    for (int32_t i = drawn; i < end; i++) {
        row[i] = EMPTY_COLOUR;
    }
    if ((window->flags & WINDOW_CAN_RESIZE) != 0) {
        draw_grip(window, down, start, end, row);
    }
}

/* ---- Looking for changes ---- */

/* Copies words, and returns whether any of them were different. */
static bool take(uint32_t *to, const volatile uint32_t *from, uint32_t count)
{
    uint32_t difference = 0;

    for (uint32_t i = 0; i < count; i++) {
        const uint32_t word = from[i];

        difference |= to[i] ^ word;
        to[i] = word;
    }
    return difference != 0;
}

static void look_at(const struct window *window)
{
    const struct shared *shared = window->box->shared;
    const uint32_t *from = (const uint32_t *)(const void *)shared->picture;
    const uint32_t number = (uint32_t)(window->box - boxes);
    struct area changed = {.left = window->left, .right = window->left + PICTURE_WIDTH};

    if (take(copies[number].colours, shared->colours, COLOUR_COUNT)) {
        window_redraw(window);
        tile_changed(window);
    }
    for (int32_t y = 0; y < PICTURE_HEIGHT_SHOWN; y++) {
        const bool is_changed =
            take(copies[number].lines[y], from + (y * WORDS_IN_LINE), WORDS_IN_LINE);

        if (is_changed && window->is_small) {
            tile_changed(window);
            continue;
        }
        /* Lines that follow each other make one area. */
        if (is_changed && changed.bottom != window->top + y) {
            screen_changed(changed);
            changed.top = window->top + y;
        }
        if (is_changed) {
            changed.bottom = window->top + y + 1;
        }
    }
    screen_changed(changed);
}

void picture_look(void)
{
    const struct window *window;

    for (uint32_t depth = 0; (window = window_at_depth(depth)); depth++) {
        if (window->is_whole) {
            look_at(window);
        }
    }
    for (uint32_t i = 0; (window = window_tile(i)); i++) {
        if (window->is_whole) {
            look_at(window);
        }
    }
}

/* ---- The kernel's own text ---- */

void picture_clear(struct box *box)
{
    clear_bytes(box->shared->picture, sizeof box->shared->picture);
    box->shared->colours[PAPER] = PAPER_COLOUR;
    box->shared->colours[INK] = INK_COLOUR;
}

/* The text is a line in from the edges. */
void picture_write_text(struct box *box, uint32_t row, const char *text)
{
    uint8_t *to =
        box->shared->picture + ((row + 1) * CHARACTER_HEIGHT * PICTURE_WIDTH) + CHARACTER_WIDTH;

    for (; *text; text++) {
        for (uint32_t i = 0; i < CHARACTER_HEIGHT * CHARACTER_WIDTH; i++) {
            const uint32_t x = i % CHARACTER_WIDTH;
            const uint32_t y = i / CHARACTER_WIDTH;

            to[(y * PICTURE_WIDTH) + x] = shape_has_ink(*text, x, y) ? INK : PAPER;
        }
        to += CHARACTER_WIDTH;
    }
}
