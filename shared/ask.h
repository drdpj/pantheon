/* How a program in a box calls the kernel. calls.h has the calls. */
#ifndef ASK_H
#define ASK_H

#include "calls.h"

#ifdef __aarch64__
#define ASK_REGISTER "w"
#else
#define ASK_REGISTER "r"
#endif

static inline int32_t ask(enum call number, uint32_t a, uint32_t b, uint32_t c, uint32_t d)
{
#ifdef __i386__
    int32_t result;

    __asm__ volatile("int $0x80"
                     : "=a"(result)
                     : "a"(number), "b"(a), "c"(b), "d"(c), "S"(d)
                     : "memory");
    return result;
#else
    register uint32_t r0 __asm__(ASK_REGISTER "0") = number;
    register uint32_t r1 __asm__(ASK_REGISTER "1") = a;
    register uint32_t r2 __asm__(ASK_REGISTER "2") = b;
    register uint32_t r3 __asm__(ASK_REGISTER "3") = c;
    register uint32_t r4 __asm__(ASK_REGISTER "4") = d;

    __asm__ volatile("svc #0" : "+r"(r0) : "r"(r1), "r"(r2), "r"(r3), "r"(r4) : "memory");
    return (int32_t)r0;
#endif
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
