/* Drawing in the picture that the box shares with the kernel. */
#ifndef DRAW_H
#define DRAW_H

#include <stdint.h>

/* The numbers of the colours that draw_start sets. */
enum {
    COLOUR_PAPER,
    COLOUR_INK,
    COLOUR_PANEL,
    COLOUR_FIRST_BOX, /* one for each box */
};

void draw_start(void);
/* Places are in dots from the top left corner. Nothing may go over the edge. */
void draw_block(uint32_t left, uint32_t top, uint32_t width, uint32_t height, uint8_t colour);
void draw_text(uint32_t left, uint32_t top, const char *text, uint8_t colour);
/* Writes a number, and then the text. */
void draw_number(uint32_t left, uint32_t top, uint32_t number, const char *text);

#endif
