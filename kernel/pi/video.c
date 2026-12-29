/* The Pi's screen. The graphics chip makes it as large as the television or monitor allows. */
#include "../kernel.h"
#include "../../../decompile/pi/pi.h"

/* What to ask the graphics chip for. */
enum {
    ALLOCATE = 0x40001,
    GET_ROW_SIZE = 0x40008,
    SET_SHOWN_SIZE = 0x48003,
    SET_SIZE = 0x48004,
    SET_BITS = 0x48005,
    SET_ORDER = 0x48006,
    SET_CLEARNESS = 0x48007,
    SET_PLACE = 0x48009,
};

enum {
    BITS = 32,
    BLUE_FIRST = 0,
    NOT_CLEAR = 2, /* the top byte of a dot means nothing */
};

static const uint32_t MEMORY_ONLY = 0x3FFFFFFFu; /* without what makes it an address on the bus */

/* Asks for a picture. Returns its physical address, or 0 if it can't have the one that is
   wanted. */
static uint32_t ask_for_picture(uint32_t *size_in_bytes)
{
    uint32_t size[] = {SCREEN_WIDTH, SCREEN_HEIGHT};
    uint32_t place[] = {0, 0};
    uint32_t bits = BITS;
    uint32_t order = BLUE_FIRST;
    uint32_t clearness = NOT_CLEAR;
    uint32_t memory[] = {PAGE_SIZE, 0}; /* the answer is where it is, and how many bytes */
    uint32_t row_size = 0;

    if (!mailbox_ask(SET_SHOWN_SIZE, size, 2) || !mailbox_ask(SET_SIZE, size, 2) ||
        !mailbox_ask(SET_BITS, &bits, 1) || !mailbox_ask(SET_ORDER, &order, 1)) {
        return 0;
    }
    (void)mailbox_ask(SET_CLEARNESS, &clearness, 1);
    if (!mailbox_ask(SET_PLACE, place, 2) || !mailbox_ask(ALLOCATE, memory, 2) ||
        !mailbox_ask(GET_ROW_SIZE, &row_size, 1)) {
        return 0;
    }
    if (size[0] != SCREEN_WIDTH || size[1] != SCREEN_HEIGHT || bits != BITS ||
        order != BLUE_FIRST || row_size != SCREEN_WIDTH * sizeof(uint32_t)) {
        return 0;
    }
    *size_in_bytes = memory[1];
    return memory[0] & MEMORY_ONLY;
}

uint32_t *video_start(void)
{
    uint32_t size = 0;
    const uint32_t physical = ask_for_picture(&size);
    const uint32_t in_block = physical % TABLES_BLOCK;

    if (physical == 0) {
        return 0;
    }
    size = (in_block + size + TABLES_BLOCK - 1) & ~(uint32_t)(TABLES_BLOCK - 1);
    tables_map(SCREEN_BASE, physical - in_block, size, TABLES_NOT_CACHED);
    return (uint32_t *)(SCREEN_BASE + in_block);
}
