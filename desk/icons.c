/* The pictures on the dock's tiles, made from blocks and lines. */
#include "icons.h"

struct block {
    int32_t left, top;
    uint32_t width, height;
    uint32_t colour;
};

static void draw_blocks(const struct window_picture *picture, int32_t left, int32_t top,
                        const struct block *blocks, uint32_t count)
{
    for (uint32_t i = 0; i < count; i++) {
        const struct window_area area = {
            left + blocks[i].left,
            top + blocks[i].top,
            blocks[i].width,
            blocks[i].height,
        };

        draw_block(picture, area, blocks[i].colour);
    }
}

#define COUNT(array) (sizeof(array) / sizeof *(array))

/* The Pantheon in Rome: a dome, a roof, and columns. */
void icon_temple(const struct window_picture *picture, int32_t left, int32_t top)
{
    static const struct block blocks[] = {
        {12, 3, 16, 2, 0xC8B890},  {9, 5, 22, 2, 0xC8B890},   {7, 7, 26, 3, 0xB0A078},
        {18, 10, 4, 1, 0xF0E4C0},  {14, 11, 12, 1, 0xF0E4C0}, {10, 12, 20, 1, 0xF0E4C0},
        {6, 13, 28, 1, 0xF0E4C0},  {3, 14, 34, 3, 0xF0E4C0},  {5, 17, 30, 15, 0x584830},
        {5, 17, 3, 15, 0xE0D0A8},  {11, 17, 3, 15, 0xE0D0A8}, {17, 17, 3, 15, 0xE0D0A8},
        {23, 17, 3, 15, 0xE0D0A8}, {29, 17, 3, 15, 0xE0D0A8}, {3, 32, 34, 2, 0xD0C098},
        {1, 34, 38, 3, 0xB0A078},
    };

    draw_blocks(picture, left, top, blocks, COUNT(blocks));
}

void icon_prompt(const struct window_picture *picture, int32_t left, int32_t top)
{
    static const struct block blocks[] = {
        {1, 4, 38, 32, 0x0C1018},
        {3, 10, 34, 24, 0x000000},
        {3, 6, 34, 4, 0xFFC040},
        {24, 26, 8, 2, 0xE8E8F0},
    };

    draw_blocks(picture, left, top, blocks, COUNT(blocks));
    (void)draw_text(picture, left + 6, top + 14, "->", 0xE8E8F0);
}

void icon_folder(const struct window_picture *picture, int32_t left, int32_t top)
{
    static const struct block blocks[] = {
        {3, 7, 15, 5, 0xC88820},   {3, 11, 34, 23, 0xC88820}, {9, 9, 24, 8, 0xF4F0E0},
        {3, 15, 34, 19, 0xF0B840}, {3, 15, 34, 1, 0xFFDC88},  {3, 33, 34, 1, 0xA87018},
    };

    draw_blocks(picture, left, top, blocks, COUNT(blocks));
}

void icon_page(const struct window_picture *picture, int32_t left, int32_t top)
{
    static const struct block blocks[] = {
        {7, 3, 24, 34, 0xF4F0E0},  {11, 9, 16, 1, 0x8090A8},  {11, 13, 14, 1, 0x8090A8},
        {11, 17, 16, 1, 0x8090A8}, {11, 21, 10, 1, 0x8090A8}, {11, 25, 14, 1, 0x8090A8},
    };

    draw_blocks(picture, left, top, blocks, COUNT(blocks));
    draw_line(picture, left + 35, top + 14, left + 21, top + 30, 4, 0xE08020);
    draw_line(picture, left + 20, top + 31, left + 18, top + 34, 2, 0x202020);
}

void icon_brush(const struct window_picture *picture, int32_t left, int32_t top)
{
    static const struct block blocks[] = {
        {5, 14, 30, 16, 0xE0D0A8}, {9, 10, 22, 24, 0xE0D0A8}, {11, 14, 5, 5, 0xD02020},
        {20, 12, 5, 5, 0xD8C020},  {28, 18, 5, 5, 0x20A040},  {9, 23, 5, 5, 0x2060D0},
        {19, 26, 6, 5, 0x584830},
    };

    draw_blocks(picture, left, top, blocks, COUNT(blocks));
    draw_line(picture, left + 36, top + 3, left + 24, top + 20, 3, 0x805030);
    draw_line(picture, left + 23, top + 21, left + 21, top + 24, 4, 0x202020);
}

void icon_graph(const struct window_picture *picture, int32_t left, int32_t top)
{
    static const struct block blocks[] = {
        {2, 4, 36, 32, 0x101828},  {5, 26, 4, 8, 0xFFB040},   {11, 18, 4, 16, 0x60D080},
        {17, 22, 4, 12, 0x60B0FF}, {23, 10, 4, 24, 0xE080D0}, {29, 15, 4, 19, 0xE0E060},
    };

    draw_blocks(picture, left, top, blocks, COUNT(blocks));
}
