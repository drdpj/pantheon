/* Drawing blocks, lines and text. The characters are the BBC Micro's. */
#include "draw.h"
#include "../../decompile/io/io_shapes.h"

enum {
    FIRST_CHARACTER = 32,
    CHARACTER_COUNT = sizeof ordinary_shapes / sizeof *ordinary_shapes,
    MOST_DIGITS = 10,
};

static uint32_t *row_of(const struct window_picture *picture, int32_t y)
{
    return (uint32_t *)(void *)((uint8_t *)picture->dots + ((uint32_t)y * picture->row_bytes));
}

static int32_t limit(int32_t value, uint32_t most)
{
    if (value < 0) {
        return 0;
    }
    return value < (int32_t)most ? value : (int32_t)most;
}

void draw_block(const struct window_picture *picture, struct window_area area, uint32_t colour)
{
    const int32_t left = limit(area.left, picture->width);
    const int32_t right = limit(area.left + (int32_t)area.width, picture->width);
    const int32_t bottom = limit(area.top + (int32_t)area.height, picture->height);

    for (int32_t y = limit(area.top, picture->height); y < bottom; y++) {
        uint32_t *row = row_of(picture, y);

        for (int32_t x = left; x < right; x++) {
            row[x] = colour;
        }
    }
}

static int32_t size_of(int32_t value)
{
    return value < 0 ? -value : value;
}

/* Bresenham's way: a step at a time along the longer side, and "error" says when to take one along
   the shorter. */
void draw_line(const struct window_picture *picture, int32_t x0, int32_t y0, int32_t x1, int32_t y1,
               uint32_t thickness, uint32_t colour)
{
    const int32_t across = size_of(x1 - x0);
    const int32_t down = size_of(y1 - y0);
    const int32_t half = (int32_t)thickness / 2;
    int32_t error = across - down;

    for (;;) {
        const struct window_area dot = {x0 - half, y0 - half, thickness, thickness};
        const int32_t twice = 2 * error;

        draw_block(picture, dot, colour);
        if (x0 == x1 && y0 == y1) {
            return;
        }
        if (twice > -down) {
            error -= down;
            x0 += x0 < x1 ? 1 : -1;
        }
        if (twice < across) {
            error += across;
            y0 += y0 < y1 ? 1 : -1;
        }
    }
}

static void draw_character(const struct window_picture *picture, int32_t left, int32_t top, char c,
                           uint32_t colour)
{
    const uint32_t number = (uint32_t)(uint8_t)c - FIRST_CHARACTER;

    if (number >= CHARACTER_COUNT) {
        return;
    }
    for (int32_t y = 0; y < DRAW_CHARACTER_HEIGHT; y++) {
        const uint32_t line = ordinary_shapes[number][y / 2]; /* each is used twice */

        for (int32_t x = 0; x < DRAW_CHARACTER_WIDTH; x++) {
            const struct window_area dot = {left + x, top + y, 1, 1};

            if ((line << x & 0x80) != 0) {
                draw_block(picture, dot, colour);
            }
        }
    }
}

int32_t draw_text(const struct window_picture *picture, int32_t left, int32_t top, const char *text,
                  uint32_t colour)
{
    for (; *text; text++) {
        draw_character(picture, left, top, *text, colour);
        left += DRAW_CHARACTER_WIDTH;
    }
    return left;
}

int32_t draw_number(const struct window_picture *picture, int32_t left, int32_t top,
                    uint32_t number, uint32_t colour)
{
    char digits[MOST_DIGITS + 1];
    uint32_t first = MOST_DIGITS;

    digits[MOST_DIGITS] = 0;
    do {
        first--;
        digits[first] = (char)('0' + (number % 10));
        number /= 10;
    } while (number != 0);
    return draw_text(picture, left, top, digits + first, colour);
}
