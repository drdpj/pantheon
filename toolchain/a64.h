/* What the parts for AArch64 share. */
#ifndef A64_H
#define A64_H

#include "arm.h"

enum {
    A64_ZERO = 31,  /* a register that is always 0, where the stack pointer can't be */
    A64_SPARE = 17, /* for arm_add_number */
};

/* ---- a64_emit.c ---- */

void a64_want_flags(uint32_t from);
void a64_settle_flags(const struct instruction *next_one);

/* ---- a64_memory.c ---- */

/* Loads or stores something of 1 to 8 bytes. */
void a64_transfer(uint32_t code, uint32_t size, uint32_t number, struct arm_place place);

/* ---- a64_target.c ---- */

/* The bits of a number for a pair of instructions, which have 16 each. */
void a64_split(uint32_t pair[2], uint32_t number);

#endif
