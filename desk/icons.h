/* The pictures on the dock's tiles. */
#ifndef ICONS_H
#define ICONS_H

#include "../windows/draw.h"

/* Each draws in a square of ICON_SIZE, from this place. */
enum {
    ICON_SIZE = 40,
};

typedef void (*icon_t)(const struct window_picture *picture, int32_t left, int32_t top);

void icon_temple(const struct window_picture *picture, int32_t left, int32_t top);
void icon_prompt(const struct window_picture *picture, int32_t left, int32_t top);
void icon_folder(const struct window_picture *picture, int32_t left, int32_t top);
void icon_page(const struct window_picture *picture, int32_t left, int32_t top);
void icon_brush(const struct window_picture *picture, int32_t left, int32_t top);
void icon_graph(const struct window_picture *picture, int32_t left, int32_t top);

#endif
