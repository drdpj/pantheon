/* The blocks of the discs that were read lately, one at a time. A FAT disc's directories and its
   table are read like that, in tiny pieces, and the same ones again and again.

   What is written goes to the disc at once, and here too. So this never has anything that the disc
   doesn't. Pantheon's own filing system has cache.c instead, which writes later. */
#include "kernel.h"

enum {
    PLACES = 512, /* 256 KB. A block has only one place where it can be */
    SPREAD = 131, /* so that the same blocks of two discs have different places */
    BLOCK_BYTES = 512,
};

static struct recent {
    bool is_used;
    uint32_t disc;
    uint32_t block;
    uint8_t bytes[BLOCK_BYTES] __attribute__((aligned(8)));
} recent[PLACES];

static struct recent *place_of(uint32_t disc, uint32_t block)
{
    return &recent[(block + (disc * SPREAD)) % PLACES];
}

static bool has(const struct recent *place, uint32_t disc, uint32_t block)
{
    return place->is_used && place->disc == disc && place->block == block;
}

bool recent_get(uint32_t disc, uint32_t block, uint8_t *to)
{
    const struct recent *const place = place_of(disc, block);

    if (!has(place, disc, block)) {
        return false;
    }
    copy_bytes(to, place->bytes, BLOCK_BYTES);
    return true;
}

void recent_keep(uint32_t disc, uint32_t block, const uint8_t *from)
{
    struct recent *const place = place_of(disc, block);

    place->is_used = true;
    place->disc = disc;
    place->block = block;
    copy_bytes(place->bytes, from, BLOCK_BYTES);
}

void recent_forget(uint32_t disc, uint32_t block, uint32_t count)
{
    for (uint32_t i = 0; i < count; i++) {
        struct recent *const place = place_of(disc, block + i);

        if (has(place, disc, block + i)) {
            place->is_used = false;
        }
    }
}
