/* Windows that the user has made small. Each is a tile at the bottom of the screen, with a picture
   of what the window would show now, and the beginning of its title. A click brings it back. */
#include "desktop.h"

enum {
    TILE_STEP = 68, /* from one to the next */
    TILE_SIZE = 64,
    TILE_MARGIN = 4,
    PICTURE_LEFT = 4, /* in a tile */
    PICTURE_TOP = 4,
    PICTURE_ACROSS = 56,
    PICTURE_DOWN = 38,
    TITLE_TOP = 45,
    TITLE_LETTERS = 7,
    FACE = 0x2A3650,
    LIGHT = 0x5A6C8C,
    DARK = 0x0C1018,
    INK = 0xC8D0E0,
    TOP = SCREEN_HEIGHT - TILE_STEP,
};

/* Where the tile with some number begins. */
static int32_t tile_left(uint32_t number)
{
    return TILE_MARGIN + ((int32_t)number * TILE_STEP);
}

struct window *tile_at(int32_t x, int32_t y)
{
    const int32_t across = x - TILE_MARGIN;

    if (y < TOP || y >= TOP + TILE_SIZE || across < 0 || across % TILE_STEP >= TILE_SIZE) {
        return 0;
    }
    return window_tile((uint32_t)(across / TILE_STEP));
}

void tile_all_changed(void)
{
    const struct area all = {0, TOP, SCREEN_WIDTH, SCREEN_HEIGHT};

    screen_changed(all);
}

void tile_changed(const struct window *window)
{
    for (uint32_t i = 0; window_tile(i); i++) {
        const struct area area = {tile_left(i), TOP, tile_left(i) + TILE_SIZE, TOP + TILE_SIZE};

        if (window_tile(i) == window) {
            screen_changed(area);
        }
    }
}

/* A dot of the small picture is the middle colour of some that are spread over what it stands for.
   With only one, thin lines and letters would nearly all be lost. */
static uint32_t small_dot(const struct window *window, uint32_t x, uint32_t y)
{
    enum {
        EACH_WAY = 3,
        SAMPLES = EACH_WAY * EACH_WAY,
    };

    uint32_t red = 0;
    uint32_t green = 0;
    uint32_t blue = 0;

    for (uint32_t i = 0; i < SAMPLES; i++) {
        const uint32_t across = (x * EACH_WAY) + (i % EACH_WAY);
        const uint32_t down = (y * EACH_WAY) + (i / EACH_WAY);
        const uint32_t dot =
            picture_dot(window, across * window->picture_width / (PICTURE_ACROSS * EACH_WAY),
                        down * window->picture_height / (PICTURE_DOWN * EACH_WAY));

        red += dot >> 16 & 0xFF;
        green += dot >> 8 & 0xFF;
        blue += dot & 0xFF;
    }
    return (red / SAMPLES) << 16 | (green / SAMPLES) << 8 | (blue / SAMPLES);
}

/* The colour of a dot of a tile. */
static uint32_t tile_dot(const struct window *window, int32_t across, int32_t down)
{
    const int32_t x = across - PICTURE_LEFT;
    const int32_t y = down - PICTURE_TOP;
    const int32_t line = down - TITLE_TOP;

    if (across == 0 || down == 0) {
        return LIGHT;
    }
    if (across == TILE_SIZE - 1 || down == TILE_SIZE - 1) {
        return DARK;
    }
    if (x >= 0 && x < PICTURE_ACROSS && y >= 0 && y < PICTURE_DOWN) {
        return small_dot(window, (uint32_t)x, (uint32_t)y);
    }
    if (line >= 0 && line < CHARACTER_HEIGHT && x >= 0 && x < TITLE_LETTERS * CHARACTER_WIDTH) {
        uint32_t length = 0;

        while (length < TITLE_LETTERS && window->title[length]) {
            length++;
        }
        /* A short title is in the middle. */
        const int32_t in_text = x - ((TITLE_LETTERS - (int32_t)length) * CHARACTER_WIDTH / 2);
        if (in_text >= 0 && in_text < (int32_t)length * CHARACTER_WIDTH &&
            shape_has_ink(window->title[in_text / CHARACTER_WIDTH],
                          (uint32_t)in_text % CHARACTER_WIDTH, (uint32_t)line)) {
            return INK;
        }
    }
    return FACE;
}

void tile_draw_row(int32_t y, int32_t from, int32_t to, uint32_t *row)
{
    if (y < TOP || y >= TOP + TILE_SIZE) {
        return;
    }
    for (uint32_t i = 0; window_tile(i); i++) {
        const int32_t left = tile_left(i);
        const int32_t start = from > left ? from : left;

        for (int32_t x = start; x < to && x < left + TILE_SIZE; x++) {
            row[x] = tile_dot(window_tile(i), x - left, y - TOP);
        }
    }
}
