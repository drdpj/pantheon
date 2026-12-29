/* "pc:paint": a small program for drawing with the mouse, as an example of one that uses everything
   in window.h: the pointer, keys, a window that can have another size, and one that can be closed.

   The left button draws with the colour that was chosen at the top, and the right one with the
   paper's. The keys 1 to 9 choose how thick the line is, and C clears the picture. */
#include "box.h"
#include "../../decompile/system/prompt.h"
#include "../windows/draw.h"

enum {
    WIDTH = 480,
    HEIGHT = 360,
    BAR = 28, /* the colours to choose from, along the top */
    BAR_COLOUR = 0xD0D4DC,
    BAR_INK = 0x202020,
    PAPER = 0xFFFFFF,
    USUAL_THICKNESS = 3,
};

static const uint32_t colours[] = {
    0x000000, 0xD02020, 0xE08020, 0xD8C020, 0x20A040, 0x2060D0, 0x8030B0, 0x805030,
};

enum {
    COLOUR_NUMBER = sizeof colours / sizeof *colours,
    MOST_DOTS = WINDOW_WIDEST * WINDOW_HIGHEST,
};

static window_t window;
static struct window_picture picture;
static uint32_t chosen;
static uint32_t thickness = USUAL_THICKNESS;
static uint32_t buttons; /* that were down at the last event, and where that was */
static int32_t last_x;
static int32_t last_y;

/* ---- Drawing ---- */

static void draw_bar(void)
{
    const struct window_area bar = {0, 0, picture.width, BAR};
    int32_t next;

    draw_block(&picture, bar, BAR_COLOUR);
    for (int32_t i = 0; i < COLOUR_NUMBER; i++) {
        const struct window_area edge = {(i * BAR) + 1, 1, BAR - 2, BAR - 2};
        const struct window_area inside = {(i * BAR) + 4, 4, BAR - 8, BAR - 8};

        draw_block(&picture, edge, i == (int32_t)chosen ? BAR_INK : BAR_COLOUR);
        draw_block(&picture, inside, colours[i]);
    }
    next = draw_text(&picture, (COLOUR_NUMBER * BAR) + 8, 6, "Line ", BAR_INK);
    next = draw_number(&picture, next, 6, thickness, BAR_INK);
    (void)draw_text(&picture, next, 6, "  C: clear", BAR_INK);
    (void)window_changed(window, &bar);
}

static void clear(void)
{
    const struct window_area all = {0, 0, picture.width, picture.height};

    draw_block(&picture, all, PAPER);
    draw_bar();
    (void)window_changed(window, 0);
}

static int32_t smaller(int32_t a, int32_t b)
{
    return a < b ? a : b;
}

/* Draws from where the pointer was to where it is. */
static void draw_to(int32_t x, int32_t y, uint32_t colour)
{
    const int32_t across = x > last_x ? x - last_x : last_x - x;
    const int32_t down = y > last_y ? y - last_y : last_y - y;
    struct window_area area = {
        .left = smaller(x, last_x) - (int32_t)thickness,
        .top = smaller(y, last_y) - (int32_t)thickness,
        .width = (uint32_t)across + (2 * thickness),
        .height = (uint32_t)down + (2 * thickness),
    };

    draw_line(&picture, last_x, last_y, x, y, thickness, colour);
    if (area.top <= BAR) {
        draw_bar();
    }
    area.left = area.left < 0 ? 0 : area.left;
    area.top = area.top < 0 ? 0 : area.top;
    (void)window_changed(window, &area);
}

/* ---- Events ---- */

static void point(int32_t x, int32_t y, uint32_t now)
{
    const bool is_new = buttons == 0 && now != 0;

    if (is_new && y < BAR) {
        if (x < COLOUR_NUMBER * BAR) {
            chosen = (uint32_t)(x / BAR);
            draw_bar();
        }
        return; /* the rest of this doesn't draw, as "buttons" stays 0 */
    }
    if (is_new) {
        last_x = x;
        last_y = y;
    }
    if (buttons != 0 || is_new) {
        draw_to(x, y, ((now | buttons) & WINDOW_LEFT) != 0 ? colours[chosen] : PAPER);
    }
    buttons = now;
    last_x = x;
    last_y = y;
}

static void press(uint32_t character)
{
    if (character >= '1' && character <= '9') {
        thickness = character - '0';
        draw_bar();
    } else if (character == 'c' || character == 'C') {
        clear();
    }
}

/* The new picture is empty, so what was drawn is kept meanwhile. */
static void change_size(uint32_t width, uint32_t height)
{
    static uint32_t kept[MOST_DOTS];
    const struct window_picture old = picture;
    const uint32_t old_row = old.row_bytes / 4;

    for (uint32_t i = 0; i < old_row * old.height; i++) {
        kept[i] = ((const uint32_t *)old.dots)[i];
    }
    if (window_accept_size(window, width, height) < 0) {
        (void)window_picture(window, &picture);
        return;
    }
    (void)window_picture(window, &picture);
    clear();
    for (uint32_t y = 0; y < old.height && y < picture.height; y++) {
        uint32_t *to = (uint32_t *)picture.dots + (y * picture.row_bytes / 4);

        for (uint32_t x = 0; x < old.width && x < picture.width; x++) {
            to[x] = kept[(y * old_row) + x];
        }
    }
    draw_bar();
    (void)window_changed(window, 0);
}

void command_paint(const char *argument)
{
    static const struct window_description description = {
        .title = "Paint",
        .width = WIDTH,
        .height = HEIGHT,
        .format = WINDOW_COLOURED,
        .flags = WINDOW_CAN_RESIZE | WINDOW_CAN_CLOSE,
    };
    struct window_event event = {.kind = WINDOW_NOTHING};

    (void)argument;
    window = window_open(&description);
    if (window < 0) {
        prompt_put("There is no room for a window\n");
        return;
    }
    chosen = 0;
    thickness = USUAL_THICKNESS;
    buttons = 0;
    (void)window_picture(window, &picture);
    clear();
    while (event.kind != WINDOW_CLOSING) {
        if (window_next_event(&event) != 1) {
            event.kind = WINDOW_NOTHING;
            if (box_wait() < 0) {
                break;
            }
        } else if (event.kind == WINDOW_POINTER) {
            point(event.is.pointer.x, event.is.pointer.y, event.is.pointer.buttons);
        } else if (event.kind == WINDOW_KEY && event.is.key.is_down != 0) {
            press(event.is.key.character);
        } else if (event.kind == WINDOW_SIZED) {
            change_size(event.is.size.width, event.is.size.height);
        }
    }
    (void)window_close(window);
}
