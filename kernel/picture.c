/* What is on the screen. Each box draws a picture in its own memory, as a BBC Micro would show it.
   This copies those pictures to the screen, 25 times in a second, but only the lines that have
   changed. */
#include "kernel.h"
#include "../../decompile/io/io_shapes.h"

enum {
    WORDS_IN_LINE = PICTURE_WIDTH / 4,
    FRAME = 2, /* how thick it is, around each picture when all are shown */
    FRONT_COLOUR = 0xFFD040,
    OTHER_COLOUR = 0x404040,
    GAP_COLOUR = 0x000000,
    CHARACTER_WIDTH = 8,
    CHARACTER_HEIGHT = 16, /* each line of a shape is used twice */
    FIRST_CHARACTER = 32,
    PAPER = 0,
    INK = 1,
};

static uint32_t *screen;
static bool shows_all = true;
static bool is_forgotten; /* it must all be drawn again */

/* What has been drawn already. */
static struct {
    uint32_t colours[COLOUR_COUNT];
    uint32_t lines[PICTURE_HEIGHT_SHOWN][WORDS_IN_LINE];
} drawn[MOST_BOXES];

bool picture_start(void)
{
    screen = video_start();
    picture_forget();
    return screen != 0;
}

void picture_forget(void)
{
    is_forgotten = true;
}

void picture_change_view(void)
{
    shows_all = !shows_all;
    picture_forget();
}

/* ---- Frames ---- */

/* The place of a box's picture on the screen, when all are shown. */
static uint32_t *corner_of(uint32_t number)
{
    const uint32_t left = GAP_ACROSS + (number % 2 * (PICTURE_WIDTH + GAP_ACROSS));
    const uint32_t top = GAP_DOWN + (number / 2 * (PICTURE_HEIGHT_SHOWN + GAP_DOWN));

    return screen + (top * SCREEN_WIDTH) + left;
}

static void fill(uint32_t *to, uint32_t width, uint32_t height, uint32_t colour)
{
    for (uint32_t y = 0; y < height; y++) {
        for (uint32_t x = 0; x < width; x++) {
            to[(y * SCREEN_WIDTH) + x] = colour;
        }
    }
}

static void draw_frame(uint32_t number)
{
    uint32_t *corner = corner_of(number) - (FRAME * SCREEN_WIDTH) - FRAME;
    const uint32_t width = PICTURE_WIDTH + (2 * FRAME);
    const uint32_t height = PICTURE_HEIGHT_SHOWN + (2 * FRAME);
    const uint32_t colour = &boxes[number] == front ? FRONT_COLOUR : OTHER_COLOUR;

    fill(corner, width, FRAME, colour);
    fill(corner + ((height - FRAME) * SCREEN_WIDTH), width, FRAME, colour);
    fill(corner, FRAME, height, colour);
    fill(corner + width - FRAME, FRAME, height, colour);
}

/* Draws what is around the pictures. */
static void draw_gaps(void)
{
    fill(screen, SCREEN_WIDTH, SCREEN_HEIGHT, GAP_COLOUR);
    for (uint32_t i = 0; shows_all && i < MOST_BOXES; i++) {
        draw_frame(i);
    }
}

/* ---- Lines ---- */

/* Draws a line of a picture that has a quarter of the screen. */
static void draw_small(uint32_t number, uint32_t y)
{
    const uint8_t *from = (const uint8_t *)drawn[number].lines[y];
    const uint32_t *colours = drawn[number].colours;
    uint32_t *to = corner_of(number) + (y * SCREEN_WIDTH);

    for (uint32_t x = 0; x < PICTURE_WIDTH; x++) {
        to[x] = colours[from[x]];
    }
}

/* Draws a line of the only picture, twice as large each way and in the middle. */
static void draw_large(uint32_t number, uint32_t y)
{
    const uint8_t *from = (const uint8_t *)drawn[number].lines[y];
    const uint32_t left = (SCREEN_WIDTH - (2 * PICTURE_WIDTH)) / 2;
    const uint32_t top = (SCREEN_HEIGHT - (2 * PICTURE_HEIGHT_SHOWN)) / 2;
    uint32_t *to = screen + ((top + (2 * y)) * SCREEN_WIDTH) + left;

    for (uint32_t x = 0; x < PICTURE_WIDTH; x++) {
        const uint32_t colour = drawn[number].colours[from[x]];

        to[2 * x] = colour;
        to[(2 * x) + 1] = colour;
    }
    copy_bytes(to + SCREEN_WIDTH, to, 2 * PICTURE_WIDTH * sizeof *to);
}

/* Copies a line of a box's picture. Returns whether that was a change. */
static bool take_line(uint32_t number, uint32_t y)
{
    const uint32_t *from =
        (const uint32_t *)(const void *)&boxes[number].shared->picture[y * PICTURE_WIDTH];
    uint32_t *to = drawn[number].lines[y];
    uint32_t difference = 0;

    for (uint32_t i = 0; i < WORDS_IN_LINE; i++) {
        difference |= to[i] ^ from[i];
        to[i] = from[i];
    }
    return difference != 0;
}

static bool take_colours(uint32_t number)
{
    uint32_t *to = drawn[number].colours;
    uint32_t difference = 0;

    for (uint32_t i = 0; i < COLOUR_COUNT; i++) {
        const uint32_t colour = boxes[number].shared->colours[i];

        difference |= to[i] ^ colour;
        to[i] = colour;
    }
    return difference != 0;
}

/* ---- Pictures ---- */

static void refresh_box(uint32_t number)
{
    const bool all_lines = take_colours(number) || is_forgotten;

    for (uint32_t y = 0; y < PICTURE_HEIGHT_SHOWN; y++) {
        if (take_line(number, y) || all_lines) {
            if (shows_all) {
                draw_small(number, y);
            } else {
                draw_large(number, y);
            }
        }
    }
}

void picture_refresh(void)
{
    if (is_forgotten) {
        draw_gaps();
    }
    for (uint32_t i = 0; i < MOST_BOXES; i++) {
        if (shows_all || &boxes[i] == front) {
            refresh_box(i);
        }
    }
    is_forgotten = false;
}

/* ---- The kernel's own text ---- */

void picture_clear(struct box *box)
{
    clear_bytes(box->shared->picture, sizeof box->shared->picture);
    box->shared->colours[PAPER] = 0x400000;
    box->shared->colours[INK] = 0xFFFFFF;
}

static void write_character(uint8_t *to, char c)
{
    const uint8_t *shape = ordinary_shapes[(uint8_t)c - FIRST_CHARACTER];

    for (uint32_t y = 0; y < CHARACTER_HEIGHT; y++) {
        for (uint32_t x = 0; x < CHARACTER_WIDTH; x++) {
            to[(y * PICTURE_WIDTH) + x] = (shape[y / 2] << x & 0x80) != 0 ? INK : PAPER;
        }
    }
}

/* The text is a line in from the edges. */
void picture_write_text(struct box *box, uint32_t row, const char *text)
{
    uint8_t *to =
        box->shared->picture + ((row + 1) * CHARACTER_HEIGHT * PICTURE_WIDTH) + CHARACTER_WIDTH;

    for (uint32_t i = 0; text[i]; i++) {
        write_character(to + (i * CHARACTER_WIDTH), text[i]);
    }
}
