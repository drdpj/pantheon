/* The PC's memory, in pages. Those that are free are in a list: each begins with the address of the
   next. */
#include "kernel.h"

enum {
    LARGE_PAGE = 4 * 1024 * 1024,
    KERNEL_LARGE_PAGE = 0x83, /* there, can be written, and large */
    SCREEN_LARGE_PAGES = 4,
};

struct free_page {
    struct free_page *next;
};

static struct free_page *first_free;
uint32_t memory_free_count;

uint32_t memory_physical(const void *address)
{
    return (uint32_t)(uintptr_t)address - KERNEL_BASE;
}

/* The kernel is at the bottom of the memory, and all that is after it is free. "size" is how much
   the PC has. */
void memory_start(uint32_t size)
{
    const uint32_t end = size < MOST_MEMORY ? size : MOST_MEMORY;

    for (uint32_t place = memory_physical(kernel_end); place + PAGE_SIZE <= end;
         place += PAGE_SIZE) {
        memory_give_back((void *)(uintptr_t)(KERNEL_BASE + place));
    }
    /* boot.S needed the memory at its own addresses too. Nothing does now, and a null pointer
       should be found. */
    for (uint32_t i = 0; i < KERNEL_BASE / LARGE_PAGE; i++) {
        boot_directory[i] = 0;
    }
}

void *memory_take(void)
{
    struct free_page *page = first_free;

    if (page) {
        first_free = page->next;
        memory_free_count--;
        clear_bytes(page, PAGE_SIZE);
    }
    return page;
}

void memory_give_back(void *page)
{
    struct free_page *free = page;

    free->next = first_free;
    first_free = free;
    memory_free_count++;
}

void memory_map_screen(uint32_t physical)
{
    uint32_t *entry = &boot_directory[SCREEN_BASE / LARGE_PAGE];

    for (uint32_t i = 0; i < SCREEN_LARGE_PAGES; i++) {
        entry[i] = (physical + (i * LARGE_PAGE)) | KERNEL_LARGE_PAGE;
    }
    __asm__ volatile("movl %%cr3, %%eax; movl %%eax, %%cr3" : : : "eax", "memory");
}
