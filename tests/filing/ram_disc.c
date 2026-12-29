/* A disc in memory. ram_disc.h describes this. */
#include "ram_disc.h"
#include <stdlib.h>
#include <string.h>

static uint32_t state = 1;

void random_start(uint32_t seed)
{
    state = (seed * 2654435761u) | 1;
}

uint32_t random_below(uint32_t limit)
{
    state ^= state << 13;
    state ^= state >> 17;
    state ^= state << 5;
    return (uint32_t)((uint64_t)state * limit >> 32);
}

static void *must(void *memory)
{
    if (!memory) {
        abort();
    }
    return memory;
}

/* ---- What the disc does ---- */

static bool is_summary(uint32_t block)
{
    return block == 1 || block == 2;
}

static void put(uint8_t **place, const void *from)
{
    if (!*place) {
        *place = must(malloc(PFS_BLOCK_SIZE));
    }
    (void)memcpy(*place, from, PFS_BLOCK_SIZE);
}

static void drop(uint8_t **place)
{
    free(*place);
    *place = 0;
}

static void write_out(struct ram_disc *disc, uint32_t block)
{
    if (disc->kept[block]) {
        drop(&disc->on_disc[block]);
        disc->on_disc[block] = disc->kept[block];
        disc->kept[block] = 0;
        disc->writes++;
    }
}

static void take_step(struct ram_disc *disc)
{
    disc->steps++;
    if (disc->steps == disc->cut_at) {
        ram_disc_cut(disc, disc->cut);
    }
}

static bool read(struct pfs_device *device, uint32_t block, void *to)
{
    struct ram_disc *disc = (struct ram_disc *)device;
    const uint8_t *from = disc->kept[block] ? disc->kept[block] : disc->on_disc[block];

    if (block >= device->block_count) {
        abort();
    }
    disc->reads += disc->kept[block] == 0;
    if (from) {
        (void)memcpy(to, from, PFS_BLOCK_SIZE);
    } else {
        (void)memset(to, 0, PFS_BLOCK_SIZE);
    }
    return true;
}

static bool write(struct pfs_device *device, uint32_t block, const void *from, bool summary)
{
    struct ram_disc *disc = (struct ram_disc *)device;

    if (block >= device->block_count || summary != is_summary(block)) {
        abort();
    }
    take_step(disc);
    put(&disc->kept[block], from);
    if (!disc->is_calm && random_below(16) == 0) {
        ram_disc_write_some(disc);
    }
    return true;
}

static bool is_written(struct pfs_device *device, uint32_t block)
{
    return !((struct ram_disc *)device)->kept[block];
}

static void forget(struct pfs_device *device, uint32_t block)
{
    drop(&((struct ram_disc *)device)->kept[block]);
}

/* The summary only goes when all else has. */
static bool sync(struct pfs_device *device)
{
    struct ram_disc *disc = (struct ram_disc *)device;

    for (uint32_t i = 0; i < device->block_count; i++) {
        if (!is_summary(i)) {
            write_out(disc, i);
        }
    }
    take_step(disc);
    write_out(disc, 1);
    write_out(disc, 2);
    return true;
}

void ram_disc_write_some(struct ram_disc *disc)
{
    for (uint32_t i = 0; i < disc->device.block_count; i++) {
        if (!is_summary(i) && random_below(2) == 0) {
            write_out(disc, i);
        }
    }
}

/* ---- The power ---- */

/* The disc may have been in the middle of anything. If all but the summary had been written, some
   of that may be there too, in pieces of 512 bytes. */
void ram_disc_cut(const struct ram_disc *disc, struct ram_disc *to)
{
    enum {
        PIECE = 512,
    };

    bool is_all = true;
    const uint32_t chance = random_below(3); /* none, some or all */

    ram_disc_copy(disc, to);
    for (uint32_t i = 0; i < to->device.block_count; i++) {
        const uint8_t *kept = disc->kept[i];

        if (!kept || is_summary(i)) {
            continue;
        }
        if (chance == 2 || (chance == 1 && random_below(2) == 0)) {
            put(&to->on_disc[i], kept);
        } else {
            is_all = false;
        }
    }
    for (uint32_t i = 1; is_all && i <= 2; i++) {
        uint8_t mixed[PFS_BLOCK_SIZE] = {0};

        if (!disc->kept[i]) {
            continue;
        }
        if (to->on_disc[i]) {
            (void)memcpy(mixed, to->on_disc[i], sizeof mixed);
        }
        (void)memcpy(mixed, disc->kept[i],
                     (size_t)random_below((PFS_BLOCK_SIZE / PIECE) + 1) * PIECE);
        put(&to->on_disc[i], mixed);
    }
}

/* Copies only what is really on the disc. */
void ram_disc_copy(const struct ram_disc *disc, struct ram_disc *to)
{
    ram_disc_start(to, disc->device.block_count);
    for (uint32_t i = 0; i < disc->device.block_count; i++) {
        if (disc->on_disc[i]) {
            put(&to->on_disc[i], disc->on_disc[i]);
        }
    }
}

void ram_disc_start(struct ram_disc *disc, uint32_t block_count)
{
    const struct ram_disc empty = {
        .device = {block_count, read, write, is_written, forget, sync},
        .on_disc = must(calloc(block_count, sizeof(uint8_t *))),
        .kept = must(calloc(block_count, sizeof(uint8_t *))),
    };

    *disc = empty;
}

void ram_disc_end(struct ram_disc *disc)
{
    for (uint32_t i = 0; i < disc->device.block_count; i++) {
        drop(&disc->on_disc[i]);
        drop(&disc->kept[i]);
    }
    free(disc->on_disc);
    free(disc->kept);
}
