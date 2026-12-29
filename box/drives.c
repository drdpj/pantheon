/* The machine's discs, as a box has them: decompile/hardware/hardware.h, by way of the kernel. */
#include "../../decompile/disc/blocks.h"
#include "../../decompile/hardware/hardware.h"
#include "../shared/ask.h"

struct drive {
    struct blocks blocks; /* first, so that a pointer to one is a pointer to the other */
    uint32_t number;
};

static uint32_t smaller(uint32_t a, uint32_t b)
{
    return a < b ? a : b;
}

static bool transfer(const struct blocks *blocks, enum call call, uint32_t block, uint32_t count,
                     uint32_t place)
{
    const struct drive *drive = (const struct drive *)blocks;

    while (count != 0) {
        const uint32_t some = smaller(count, DISC_MOST_BLOCKS);

        if (ask(call, drive->number, block, some, place) != 1) {
            return false;
        }
        block += some;
        place += some * BLOCK_SIZE;
        count -= some;
    }
    return true;
}

static bool read_blocks(struct blocks *blocks, uint32_t block, uint32_t count, uint8_t *to)
{
    return transfer(blocks, CALL_DISC_READ, block, count, address_of(to));
}

static bool write_blocks(struct blocks *blocks, uint32_t block, uint32_t count, const uint8_t *from)
{
    return transfer(blocks, CALL_DISC_WRITE, block, count, address_of(from));
}

struct block_device *hardware_find_disc(uint32_t number)
{
    static struct drive drives[HARDWARE_MOST_DISCS];
    struct drive *drive = &drives[number];
    const int32_t size = ask(CALL_DISC_SIZE, number, 0, 0, 0);

    if (size <= 0) {
        return 0;
    }
    drive->number = number;
    drive->blocks.read = read_blocks;
    drive->blocks.write = write_blocks;
    blocks_start(&drive->blocks, (uint32_t)size);
    return &drive->blocks.device;
}
