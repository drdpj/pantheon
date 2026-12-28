/* The BBC Micro's characters, for the kernel's own text. */
#include "desktop.h"
#include "../../decompile/io/io_shapes.h"

enum {
    FIRST = 32,
    COUNT = sizeof ordinary_shapes / sizeof *ordinary_shapes,
};

/* Each line of a shape is used twice. The text can come from a box, so it can be any at all. */
bool shape_has_ink(char c, uint32_t x, uint32_t y)
{
    const uint32_t number = (uint32_t)(uint8_t)c - FIRST;

    return number < COUNT && (ordinary_shapes[number][y / 2] << x & 0x80) != 0;
}
