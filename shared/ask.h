/* How a program in a box calls the kernel. calls.h has the calls. */
#ifndef ASK_H
#define ASK_H

#include "calls.h"

static inline int32_t ask(enum call number, uint32_t a, uint32_t b, uint32_t c, uint32_t d)
{
    int32_t result;

    __asm__ volatile("int $0x80"
                     : "=a"(result)
                     : "a"(number), "b"(a), "c"(b), "d"(c), "S"(d)
                     : "memory");
    return result;
}

/* An address, for an argument. */
static inline uint32_t address_of(const volatile void *place)
{
    return (uint32_t)(uintptr_t)place;
}

/* What the box shares with the kernel. */
static inline struct shared *shared_page(void)
{
    return (struct shared *)(uintptr_t)BOX_SHARED;
}

#endif
