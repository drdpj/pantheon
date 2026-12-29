/* The hard discs, for all the boxes. decompile/x86/ata.c does the work on a PC, and
   decompile/pi/card.c on a Pi.

   Each box has a filing system of its own, which remembers parts of the disc. So a box takes the
   lock for each thing that it does with files, such as saving one. When it is given the lock it
   learns how often the discs have changed. If that isn't what it was, it must forget what it
   remembers. */
#include "kernel.h"
#include "../../decompile/disc/blocks.h"
#include "../../decompile/hardware/hardware.h"

enum {
    MOST_CHANGES = 0x7FFFFFFF, /* so that the number is never negative */
};

static const struct box *owner; /* of the lock, or null */
static uint32_t changes;

/* Finds a disc, or returns null. Each is only looked for once. */
static struct blocks *find(uint32_t number)
{
    static struct block_device *found[HARDWARE_MOST_DISCS];
    static bool was_looked_for[HARDWARE_MOST_DISCS];

    if (number >= HARDWARE_MOST_DISCS) {
        return 0;
    }
    if (!was_looked_for[number]) {
        found[number] = hardware_find_disc(number);
        was_looked_for[number] = true;
    }
    return (struct blocks *)found[number]; /* the device is the first thing in it */
}

uint32_t disc_size(uint32_t number)
{
    const struct blocks *disc = find(number);

    return disc ? disc->device.sector_count / SECTORS_IN_BLOCK : 0;
}

/* Is this piece on the disc? */
static bool is_there(uint32_t number, uint32_t block, uint32_t count)
{
    const uint32_t size = disc_size(number);

    return block < size && count <= size - block;
}

bool disc_read(uint32_t number, uint32_t block, uint32_t count, uint8_t *to)
{
    struct blocks *disc = find(number);

    if (!is_there(number, block, count)) {
        return false;
    }
    if (count != 1) {
        return disc->read(disc, block, count, to);
    }
    if (recent_get(number, block, to)) {
        return true;
    }
    if (!disc->read(disc, block, 1, to)) {
        return false;
    }
    recent_keep(number, block, to);
    return true;
}

bool disc_write(uint32_t number, uint32_t block, uint32_t count, const uint8_t *from)
{
    struct blocks *disc = find(number);

    if (!is_there(number, block, count)) {
        return false;
    }
    recent_forget(number, block, count); /* it may only write a part */
    if (!disc->write(disc, block, count, from)) {
        return false;
    }
    if (count == 1) {
        recent_keep(number, block, from);
    }
    return true;
}

/* ---- The lock ---- */

bool disc_is_locked_by(const struct box *box)
{
    return owner == box;
}

int32_t disc_lock(const struct box *box)
{
    if (owner && owner != box) {
        return LATER;
    }
    owner = box;
    return (int32_t)changes;
}

int32_t disc_unlock(const struct box *box, bool changed)
{
    if (owner != box) {
        return CALL_REFUSED;
    }
    owner = 0;
    if (changed) {
        changes = (changes + 1) & MOST_CHANGES;
    }
    box_wake_all();
    return (int32_t)changes;
}

/* It may have changed something before it stopped. */
void disc_forget(const struct box *box)
{
    if (owner == box) {
        (void)disc_unlock(box, true);
    }
}
