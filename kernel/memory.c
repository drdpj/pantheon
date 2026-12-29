/* The machine's memory, in pages. Those that are free are in a list: each begins with the address
   of the next. */
#include "kernel.h"

struct free_page {
    struct free_page *next;
};

static struct free_page *first_free;
uint32_t memory_free_count;

uint32_t memory_physical(const void *address)
{
    return (uint32_t)((uintptr_t)address - KERNEL_BASE);
}

void memory_begin(uint32_t start, uint32_t end)
{
    for (uint32_t place = start; place + PAGE_SIZE <= end; place += PAGE_SIZE) {
        memory_give_back((void *)(KERNEL_BASE + place));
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
