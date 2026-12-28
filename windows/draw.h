/* Drawing in a window's picture, for one with WINDOW_COLOURED. Everything outside the picture is
   left out, so a place can be any at all. */
#ifndef DRAW_H
#define DRAW_H

#include "window.h"

enum {
    DRAW_CHARACTER_WIDTH = 8,
    DRAW_CHARACTER_HEIGHT = 16,
};

void draw_block(const struct window_picture *picture, struct window_area area, uint32_t colour);
void draw_line(const struct window_picture *picture, int32_t x0, int32_t y0, int32_t x1, int32_t y1,
               uint32_t thickness, uint32_t colour);
/* The place is the top left corner of the first character. Returns where the next would begin. */
int32_t draw_text(const struct window_picture *picture, int32_t left, int32_t top, const char *text,
                  uint32_t colour);
int32_t draw_number(const struct window_picture *picture, int32_t left, int32_t top,
                    uint32_t number, uint32_t colour);

#endif
