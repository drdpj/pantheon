/* AArch64: memory, the stack, and parts of registers.

   The stack pointer is only at a multiple of 4. The processor can check that it is at one of 16,
   and the kernel turns that off for programs. */
#include "a64.h"

enum {
    COUNTS_UNITS = 1U << 24, /* the offset is in things of this size. Without this, in bytes */
    BYTE_OFFSETS = 0x1FFU << 12,
    AFTERWARDS = 0x00000400U, /* the offset is added to the register after that */
};

/* Any that is near, or one that is far ahead and can be counted in things of its size. */
bool arm_offset_fits(int32_t offset, uint32_t reach, uint32_t unit)
{
    const int32_t whole = reach == 1024 ? 8 : 4; /* the largest thing that may be there */

    (void)unit;
    return (offset >= -256 && offset <= 255) ||
           (offset >= 0 && offset < 4096 && offset % whole == 0);
}

void a64_transfer(uint32_t code, uint32_t size, uint32_t number, struct arm_place place)
{
    const uint32_t offset = (uint32_t)place.offset;

    if (place.offset >= 0 && offset % size == 0) {
        code |= COUNTS_UNITS | (offset / size) << 10;
    } else {
        code |= (offset << 12) & BYTE_OFFSETS;
    }
    arm_put(code | place.base << 5 | number);
}

/* The bits for the size of a load or a store. */
static uint32_t size_bits(uint32_t size)
{
    if (size == WORD) {
        return 0x80000000U;
    }
    return size == SHORT ? 0x40000000U : 0;
}

void arm_load(uint32_t to, struct arm_place from, uint32_t size, bool has_sign)
{
    const uint32_t kind = has_sign && size != WORD ? 0x38C00000U : 0x38400000U;

    a64_transfer(kind | size_bits(size), size, to, from);
}

void arm_store(uint32_t from, struct arm_place to, uint32_t size)
{
    a64_transfer(0x38000000U | size_bits(size), size, from, to);
}

void arm_widen(uint32_t to, uint32_t from, uint32_t size, bool has_sign)
{
    const uint32_t code = size == BYTE ? 0x13001C00U : 0x13003C00U; /* sxtb and sxth */

    if (size == WORD) {
        arm_move(to, from);
    } else {
        arm_put(code | (has_sign ? 0 : 0x40000000U) | from << 5 | to);
    }
}

void arm_insert_byte(uint32_t to, uint32_t from, uint32_t shift, uint32_t spare)
{
    (void)spare;
    arm_put(0x33001C00U | ((32 - shift) & 31) << 16 | from << 5 | to); /* bfi */
}

/* ---- The stack ---- */

void arm_push(uint32_t from)
{
    arm_put(0xB81FCFE0U | from); /* str w0, [sp, #-4]! */
}

void arm_pop(uint32_t to)
{
    arm_put(0xB84047E0U | to);
}

void arm_push_frame(void)
{
    arm_put(0x29BF7BFDU); /* stp w29, w30, [sp, #-8]! */
}

void arm_pop_frame(void)
{
    arm_put(0x28C17BFDU);
}

/* ---- Copying ---- */

void arm_copy(uint32_t size, bool repeats)
{
    const uint32_t code = 0x38000000U | size_bits(size) | size << 12 | AFTERWARDS;

    if (repeats) {
        arm_put(0x34000000U | 5 << 5 | ARM_C); /* cbz, past all of this */
    }
    arm_put(code | 0x00400000U | ARM_SOURCE << 5 | ARM_T1);
    arm_put(code | ARM_TARGET << 5 | ARM_T1);
    if (repeats) {
        arm_put(0x51000400U | ARM_C << 5 | ARM_C); /* sub w1, w1, #1 */
        arm_put(0x35FFFFA0U | ARM_C);              /* cbnz, to the load */
    }
}
