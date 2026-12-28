/* Numbers for the rogue. */
#include "rogue.h"

static uint32_t seed = 1;

uint32_t random_below(uint32_t limit)
{
    seed = (seed * 1664525) + 1013904223;
    return (seed >> 8) % limit;
}

uint32_t random_odd(void)
{
    static const uint32_t edges[] = {
        0,          1,          PAGE_SIZE,  BOX_IMAGE,  BOX_MEMORY_END, BOX_SHARED,
        0x3451000,  0x3800000,  0x7FFFFFFF, 0x80000000, 0xBFFFFFFF,     0xC0000000,
        0xC0100000, 0xF0000000, 0xFFC00000, 0xFFFFFFFF,
    };
    const uint32_t edge = edges[random_below(sizeof edges / sizeof *edges)];

    switch (random_below(3)) {
    case 0:
        return edge;
    case 1:
        return edge + random_below(64) - 32;
    default:
        return random_below(1u << 24);
    }
}
