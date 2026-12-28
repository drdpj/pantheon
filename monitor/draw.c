/* Drawing blocks and text. The characters are the BBC Micro's. */
#include "draw.h"
#include "../../decompile/io/io_shapes.h"
#include "../shared/ask.h"

enum {
    CHARACTER_WIDTH = 8,
    CHARACTER_HEIGHT = 16, /* each line of a shape is used twice */
    FIRST_CHARACTER = 32,
    MOST_DIGITS = 10,
};

void draw_start(void)
{
    static const uint32_t colours[] = {
        [COLOUR_PAPER] = 0x101828,         [COLOUR_INK] = 0xE8E8F0,
        [COLOUR_PANEL] = 0x202C44,         [COLOUR_FIRST_BOX] = 0xFFB040,
        [COLOUR_FIRST_BOX + 1] = 0x60D080, [COLOUR_FIRST_BOX + 2] = 0x60B0FF,
        [COLOUR_FIRST_BOX + 3] = 0xE080D0,
    };

    for (uint32_t i = 0; i < sizeof colours / sizeof *colours; i++) {
        shared_page()->colours[i] = colours[i];
    }
}

void draw_block(uint32_t left, uint32_t top, uint32_t width, uint32_t height, uint8_t colour)
{
    for (uint32_t y = top; y < top + height; y++) {
        uint8_t *line = &shared_page()->picture[y * PICTURE_WIDTH];

        for (uint32_t x = left; x < left + width; x++) {
            line[x] = colour;
        }
    }
}

static void draw_character(uint8_t *to, char c, uint8_t colour)
{
    const uint8_t *shape = ordinary_shapes[(uint8_t)c - FIRST_CHARACTER];

    for (uint32_t y = 0; y < CHARACTER_HEIGHT; y++) {
        for (uint32_t x = 0; x < CHARACTER_WIDTH; x++) {
            if ((shape[y / 2] << x & 0x80) != 0) {
                to[(y * PICTURE_WIDTH) + x] = colour;
            }
        }
    }
}

void draw_text(uint32_t left, uint32_t top, const char *text, uint8_t colour)
{
    uint8_t *to = &shared_page()->picture[(top * PICTURE_WIDTH) + left];

    for (uint32_t i = 0; text[i]; i++) {
        draw_character(to + (i * CHARACTER_WIDTH), text[i], colour);
    }
}

void draw_number(uint32_t left, uint32_t top, uint32_t number, const char *text)
{
    char digits[MOST_DIGITS + 1];
    uint32_t first = MOST_DIGITS;

    digits[MOST_DIGITS] = 0;
    do {
        first--;
        digits[first] = (char)('0' + (number % 10));
        number /= 10;
    } while (number != 0);
    draw_text(left, top, digits + first, COLOUR_INK);
    draw_text(left + ((MOST_DIGITS - first) * CHARACTER_WIDTH), top, text, COLOUR_INK);
}
