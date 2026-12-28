/* The memory of a box. It begins with nothing but the page that it shares with the kernel. The rest
   comes when the box first touches it, so a box that could use 48 MB may only have two. */
#include "kernel.h"
#include "../windows/window.h"

enum {
    THERE = 1,
    WRITABLE = 2,
    FOR_BOX = 4,
    FLAGS = PAGE_SIZE - 1,
    ENTRIES = PAGE_SIZE / 4,
    KERNEL_ENTRY = KERNEL_BASE >> 22,
};

/* What an entry of a table or directory leads to. */
static void *page_of(uint32_t entry)
{
    return (void *)(uintptr_t)((entry & ~(uint32_t)FLAGS) + KERNEL_BASE);
}

/* The entry for an address, or null if it needs a new table and there is no memory for one. */
static uint32_t *find_entry(const struct space *space, uint32_t address)
{
    uint32_t *in_directory = &space->directory[address >> 22];

    if ((*in_directory & THERE) == 0) {
        const void *table = memory_take();

        if (!table) {
            return 0;
        }
        *in_directory = memory_physical(table) | THERE | WRITABLE | FOR_BOX;
    }
    return (uint32_t *)page_of(*in_directory) + (address / PAGE_SIZE % ENTRIES);
}

/* A page of the image that can only be read is the kernel's own, for every box with that image. */
static bool is_only_read(const struct space *space, uint32_t address)
{
    return address >= BOX_IMAGE && address < space->image->data;
}

/* Gives a box the page at an address that has none yet. */
static bool add_page(struct space *space, uint32_t *entry, uint32_t address)
{
    const uint8_t *in_image = (const uint8_t *)space->image + (address - BOX_IMAGE);

    if (is_only_read(space, address)) {
        *entry = memory_physical(in_image) | THERE | FOR_BOX;
        return true;
    }
    void *page = memory_take();
    if (!page) {
        return false;
    }
    if (address >= BOX_IMAGE && address < space->image->end) {
        copy_bytes(page, in_image, PAGE_SIZE);
    }
    *entry = memory_physical(page) | THERE | WRITABLE | FOR_BOX;
    space->pages++;
    return true;
}

static bool is_for_box(uint32_t address, uint32_t length)
{
    const uint32_t windows_end = BOX_WINDOWS + (WINDOW_MOST * WINDOW_ROOM);

    if (address >= BOX_WINDOWS) {
        return address < windows_end && length <= windows_end - address;
    }
    if (address >= BOX_SHARED) {
        return address - BOX_SHARED <= sizeof(struct shared) &&
               length <= sizeof(struct shared) - (address - BOX_SHARED);
    }
    return address < BOX_MEMORY_END && length <= BOX_MEMORY_END - address;
}

bool space_prepare(struct space *space, uint32_t address, uint32_t length, bool writes)
{
    if (!is_for_box(address, length)) {
        return false;
    }
    for (uint32_t page = address & ~(uint32_t)FLAGS; page < address + length; page += PAGE_SIZE) {
        uint32_t *entry = find_entry(space, page);

        /* Only space_add makes the pages of windows. */
        if (!entry ||
            ((*entry & THERE) == 0 && (page >= BOX_WINDOWS || !add_page(space, entry, page))) ||
            (writes && (*entry & WRITABLE) == 0)) {
            return false;
        }
    }
    return true;
}

/* ---- The pictures of windows ---- */

bool space_add(struct space *space, uint32_t address, uint32_t length)
{
    for (uint32_t at = 0; at < length; at += PAGE_SIZE) {
        uint32_t *entry = find_entry(space, address + at);
        const void *page = entry ? memory_take() : 0;

        if (!page) {
            space_remove(space, address, at);
            return false;
        }
        *entry = memory_physical(page) | THERE | WRITABLE | FOR_BOX;
        space->pages++;
    }
    return true;
}

void space_remove(struct space *space, uint32_t address, uint32_t length)
{
    for (uint32_t at = 0; at < length; at += PAGE_SIZE) {
        uint32_t *entry = find_entry(space, address + at);

        if (entry && (*entry & THERE) != 0) {
            memory_give_back(page_of(*entry));
            *entry = 0;
            space->pages--;
        }
    }
}

const uint8_t *space_find(const struct space *space, uint32_t address)
{
    const uint32_t in_directory = space->directory ? space->directory[address >> 22] : 0;

    if ((in_directory & THERE) == 0) {
        return 0;
    }
    const uint32_t entry = ((const uint32_t *)page_of(in_directory))[address / PAGE_SIZE % ENTRIES];

    return (entry & THERE) != 0 ? (const uint8_t *)page_of(entry) + (address & FLAGS) : 0;
}

/* ---- Making and ending ---- */

bool space_make(struct space *space, const struct image *image, struct shared *shared)
{
    const struct space empty = {.directory = memory_take(), .image = image};

    *space = empty;
    if (!space->directory) {
        return false;
    }
    for (uint32_t i = KERNEL_ENTRY; i < ENTRIES; i++) {
        space->directory[i] = boot_directory[i];
    }
    for (uint32_t at = 0; at < sizeof *shared; at += PAGE_SIZE) {
        uint32_t *entry = find_entry(space, BOX_SHARED + at);

        if (!entry) {
            space_destroy(space);
            return false;
        }
        *entry = memory_physical((const uint8_t *)shared + at) | THERE | WRITABLE | FOR_BOX;
    }
    return true;
}

/* Gives back the pages in a table. Those that the box can't write are the kernel's. */
static void destroy_table(uint32_t *table)
{
    for (uint32_t i = 0; i < ENTRIES; i++) {
        if ((table[i] & (THERE | WRITABLE)) == (THERE | WRITABLE)) {
            memory_give_back(page_of(table[i]));
        }
    }
}

/* The box must not be going on in this memory: space_use or schedule.c sees to that. */
void space_destroy(struct space *space)
{
    if (!space->directory) {
        return;
    }
    for (uint32_t i = 0; i < KERNEL_ENTRY; i++) {
        if ((space->directory[i] & THERE) != 0) {
            uint32_t *table = page_of(space->directory[i]);

            /* The shared pages stay, as the kernel shows what is in them. */
            if (i != BOX_SHARED >> 22) {
                destroy_table(table);
            }
            memory_give_back(table);
        }
    }
    memory_give_back(space->directory);
    space->directory = 0;
    space->pages = 0;
}

void space_use(const struct space *space)
{
    const uint32_t *directory = space && space->directory ? space->directory : boot_directory;

    __asm__ volatile("movl %0, %%cr3" : : "r"(memory_physical(directory)) : "memory");
}
