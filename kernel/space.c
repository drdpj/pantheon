/* The memory of a box. It begins with nothing but the pages that it shares with the kernel. The
   rest comes when the box first touches it, so a box that could use 48 MB may only have two. */
#include "kernel.h"
#include "../windows/window.h"

enum {
    IN_PAGE = PAGE_SIZE - 1,
};

/* What an entry of a table or directory leads to. */
static void *page_of(entry_t entry)
{
    return (void *)(KERNEL_BASE + entry_physical(entry));
}

/* The entry for an address, or null if it needs a new table and there is no memory for one. */
static entry_t *find_entry(const struct space *space, uint32_t address)
{
    entry_t *in_directory = directory_entry(space->directory, address >> DIRECTORY_SHIFT);

    if (!entry_is_there(*in_directory)) {
        const void *table = memory_take();

        if (!table) {
            return 0;
        }
        entry_set_table(in_directory, memory_physical(table));
    }
    return (entry_t *)page_of(*in_directory) + (address / PAGE_SIZE % TABLE_COUNT);
}

/* A page of the image that can only be read is the kernel's own, for every box with that image. */
static bool is_only_read(const struct space *space, uint32_t address)
{
    return address >= BOX_IMAGE && address < space->image->data;
}

/* Gives a box the page at an address that has none yet. */
static bool add_page(struct space *space, entry_t *entry, uint32_t address)
{
    const uint8_t *in_image = (const uint8_t *)space->image + (address - BOX_IMAGE);

    if (is_only_read(space, address)) {
        entry_set_page(entry, memory_physical(in_image), false);
        return true;
    }
    void *page = memory_take();
    if (!page) {
        return false;
    }
    if (address >= BOX_IMAGE && address < space->image->end) {
        copy_bytes(page, in_image, PAGE_SIZE);
    }
    entry_set_page(entry, memory_physical(page), true);
    space->pages++;
    return true;
}

static bool is_for_box(uint32_t address, uint32_t length)
{
    const uint32_t windows_end = BOX_WINDOWS + (WINDOW_MOST * WINDOW_ROOM);

    if (address >= BOX_WINDOWS) {
        return address < windows_end && length <= windows_end - address;
    }
    if (address >= BOX_PICTURE) {
        return address - BOX_PICTURE < PICTURE_WIDTH * PICTURE_HEIGHT_SHOWN &&
               length <= (PICTURE_WIDTH * PICTURE_HEIGHT_SHOWN) - (address - BOX_PICTURE);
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
    for (uint32_t page = address & ~(uint32_t)IN_PAGE; page < address + length; page += PAGE_SIZE) {
        entry_t *entry = find_entry(space, page);

        /* Only space_add makes the pages of windows. */
        if (!entry ||
            (!entry_is_there(*entry) && (page >= BOX_WINDOWS || !add_page(space, entry, page))) ||
            (writes && !entry_is_writable(*entry))) {
            return false;
        }
    }
    return true;
}

/* ---- The pictures of windows ---- */

bool space_add(struct space *space, uint32_t address, uint32_t length)
{
    for (uint32_t at = 0; at < length; at += PAGE_SIZE) {
        entry_t *entry = find_entry(space, address + at);
        const void *page = entry ? memory_take() : 0;

        if (!page) {
            space_remove(space, address, at);
            return false;
        }
        entry_set_page(entry, memory_physical(page), true);
        space->pages++;
    }
    return true;
}

void space_remove(struct space *space, uint32_t address, uint32_t length)
{
    for (uint32_t at = 0; at < length; at += PAGE_SIZE) {
        entry_t *entry = find_entry(space, address + at);

        if (entry && entry_is_there(*entry)) {
            memory_give_back(page_of(*entry));
            entry_clear(entry);
            space->pages--;
        }
    }
}

const uint8_t *space_find(const struct space *space, uint32_t address)
{
    const entry_t in_directory =
        space->directory ? *directory_entry(space->directory, address >> DIRECTORY_SHIFT) : 0;

    if (!entry_is_there(in_directory)) {
        return 0;
    }
    const entry_t entry =
        ((const entry_t *)page_of(in_directory))[address / PAGE_SIZE % TABLE_COUNT];

    return entry_is_there(entry) ? (const uint8_t *)page_of(entry) + (address & IN_PAGE) : 0;
}

/* ---- Making and ending ---- */

bool space_make(struct space *space, const struct image *image, void *const *shared)
{
    const struct space empty = {.directory = memory_take(), .image = image};

    *space = empty;
    if (!space->directory) {
        return false;
    }
    machine_begin_directory(space->directory);
    for (uint32_t i = 0; i < SHARED_PAGES; i++) {
        entry_t *entry = find_entry(space, BOX_SHARED + (i * PAGE_SIZE));

        if (!entry) {
            space_destroy(space);
            return false;
        }
        entry_set_page(entry, memory_physical(shared[i]), true);
    }
    return true;
}

/* Gives back the pages in a table. Those that the box can't write are the kernel's. */
static void destroy_table(const entry_t *table)
{
    for (uint32_t i = 0; i < TABLE_COUNT; i++) {
        if (entry_is_there(table[i]) && entry_is_writable(table[i])) {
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
    for (uint32_t i = 0; i < DIRECTORY_COUNT; i++) {
        const entry_t entry = *directory_entry(space->directory, i);

        if (entry_is_there(entry)) {
            entry_t *table = page_of(entry);

            /* The shared pages stay: box.c has those. */
            if (i != BOX_SHARED >> DIRECTORY_SHIFT) {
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
    machine_use_directory(space ? space->directory : 0);
}
