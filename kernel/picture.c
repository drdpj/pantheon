/* What is inside the frames. All of it is in the memory of the box, where the box draws. A program
   says what it has changed in its own windows. Panos draws as a BBC Micro does, whenever it likes,
   and never says. So 25 times in a second this adds up each line of its screen in a way that
   depends on every dot, and draws those again whose sum is different.

   A box that has stopped has no memory, but only a message. */
#include "desktop.h"

enum {
    WORDS_IN_LINE = PICTURE_WIDTH / 4,
    EMPTY_COLOUR = 0x303848, /* where a window is larger than its picture */
    GRIP_COLOUR = 0x8090A8,
    PAPER = 0,
    INK = 1,
    COLOURS = PICTURE_HEIGHT_SHOWN, /* the place of their sum, after those of the lines */
    SUM_COUNT = COLOURS + 1,
};

_Static_assert(SUM_COUNT * sizeof(uint32_t) <= PAGE_SIZE, "the sums are in one page");

/* ---- Drawing ---- */

static int32_t smaller(int32_t a, int32_t b)
{
    return a < b ? a : b;
}

/* Draws dots that are in one page of a box. */
static void draw_some(const struct window *window, const uint8_t *from, uint32_t count,
                      uint32_t *to)
{
    const volatile uint32_t *colours =
        window->is_whole ? window->box->shared->colours : window->colours;

    if (window->dot_bytes == 4) {
        copy_bytes(to, from, count * 4);
        return;
    }
    for (uint32_t i = 0; i < count; i++) {
        to[i] = colours[from[i]];
    }
}

/* Draws what is on the screen of a box that has stopped: two lines, a little in from the edges. */
static void draw_message(const struct box *box, uint32_t x, uint32_t y, uint32_t count,
                         uint32_t *to)
{
    static const char again[] = "Press Return to start it again";
    const uint32_t row = y / CHARACTER_HEIGHT;
    const char *text = row == 1 ? box->message : again;
    const uint32_t width = CHARACTER_WIDTH;
    uint32_t length = 0;

    while (text[length] && (row == 1 || row == 2)) {
        length++;
    }
    for (uint32_t i = 0; i < count; i++) {
        const uint32_t column = (x + i) / width;
        const bool has_ink = column >= 1 && column <= length &&
                             shape_has_ink(text[column - 1], (x + i) % width, y % CHARACTER_HEIGHT);

        to[i] = box->shared->colours[has_ink ? INK : PAPER];
    }
}

/* The pages of a picture can be anywhere in the machine's memory. The box may not have touched some
   of its Panos screen yet, and those are as if they were 0. */
void picture_draw_dots(const struct window *window, uint32_t x, uint32_t y, uint32_t count,
                       uint32_t *to)
{
    static const uint8_t zeros[PAGE_SIZE];
    uint32_t address = window_picture_address(window) + (x * window->dot_bytes) +
                       (y * window_row_bytes(window->picture_width, window->dot_bytes));

    if (window->box->state == BOX_STOPPED) {
        draw_message(window->box, x, y, count, to);
        return;
    }
    while (count != 0) {
        const uint32_t in_page = (PAGE_SIZE - (address % PAGE_SIZE)) / window->dot_bytes;
        const uint32_t some = count < in_page ? count : in_page;
        const uint8_t *from = space_find(&window->box->space, address);

        draw_some(window, from ? from : zeros, some, to);
        address += some * window->dot_bytes;
        to += some;
        count -= some;
    }
}

uint32_t picture_dot(const struct window *window, uint32_t x, uint32_t y)
{
    uint32_t dot = EMPTY_COLOUR;

    picture_draw_dots(window, x, y, 1, &dot);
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
        } else {
            picture_draw_dots(window, x, (uint32_t)down, (uint32_t)(drawn - start), row + start);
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

bool picture_begin(struct box *box)
{
    box->sums = box->sums ? box->sums : memory_take();
    if (box->sums) {
        clear_bytes(box->sums, SUM_COUNT * sizeof *box->sums);
    }
    return box->sums != 0;
}

/* Another number for nearly every other list of words. Zeros add nothing to a sum of 0. */
static uint32_t add_up(uint32_t sum, const volatile uint32_t *words, uint32_t count)
{
    const uint32_t odd = 0x9E3779B1;

    for (uint32_t i = 0; i < count; i++) {
        sum = ((sum << 5 | sum >> 27) ^ words[i]) * odd;
    }
    return sum;
}

static uint32_t line_sum(const struct box *box, uint32_t y)
{
    const uint32_t start = BOX_PICTURE + (y * PICTURE_WIDTH);
    const uint32_t in_page = (PAGE_SIZE - (start % PAGE_SIZE)) / 4;
    const uint32_t first = in_page < WORDS_IN_LINE ? in_page : WORDS_IN_LINE;
    const void *words = space_find(&box->space, start);
    uint32_t sum = words ? add_up(0, words, first) : 0;

    if (first < WORDS_IN_LINE) {
        words = space_find(&box->space, start + (first * 4));
        sum = words ? add_up(sum, words, WORDS_IN_LINE - first) : sum;
    }
    return sum;
}

/* Keeps a new sum. Returns whether it is different. */
static bool is_changed(struct box *box, uint32_t place, uint32_t sum)
{
    const bool is_other = box->sums[place] != sum;

    box->sums[place] = sum;
    return is_other;
}

static void look_at(const struct window *window)
{
    struct box *box = window->box;
    struct area changed = {.left = window->left, .right = window->left + PICTURE_WIDTH};

    if (box->state == BOX_STOPPED || !box->sums) {
        return;
    }
    if (is_changed(box, COLOURS, add_up(0, box->shared->colours, COLOUR_COUNT))) {
        window_redraw(window);
        tile_changed(window);
    }
    for (int32_t y = 0; y < PICTURE_HEIGHT_SHOWN; y++) {
        if (!is_changed(box, (uint32_t)y, line_sum(box, (uint32_t)y))) {
            continue;
        }
        if (window->is_small) {
            tile_changed(window);
            continue;
        }
        /* Lines that follow each other make one area. */
        if (changed.bottom != window->top + y) {
            screen_changed(changed);
            changed.top = window->top + y;
        }
        changed.bottom = window->top + y + 1;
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
