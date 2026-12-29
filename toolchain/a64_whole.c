/* AArch64: multiplying, dividing, shifting, and going elsewhere. */
#include "a64.h"

enum {
    CARRY = 0x20000000,
    NOT_ZERO_SKIP = 0x35000040U, /* cbnz, past the next instruction */
    /* An instruction that isn't one. The port's exceptions.c knows it as a division by 0, which
       the processor itself doesn't mind. */
    DIVIDED_BY_ZERO = 6,
};

/* One with registers of 64 bits. */
static void put_long(uint32_t code, uint32_t to, uint32_t a, uint32_t b)
{
    arm_put(code | b << 16 | a << 5 | to);
}

void arm_turn_carry(void)
{
    arm_put(0xD53B4200U | ARM_T3); /* mrs x11, nzcv */
    arm_operate_number(ARM_EOR, false, ARM_T3, ARM_T3, CARRY, ARM_T3);
    arm_put(0xD51B4200U | ARM_T3);
}

void arm_multiply(uint32_t to, uint32_t a, uint32_t b)
{
    put_long(0x1B007C00U, to, a, b);
}

void arm_multiply_long(uint32_t by, bool has_sign)
{
    put_long(has_sign ? 0x9B207C00U : 0x9BA07C00U, ARM_T1, ARM_A, by);
    arm_move(ARM_A, ARM_T1);
    arm_put(0xD360FC00U | ARM_T1 << 5 | ARM_D); /* lsr x2, x9, #32 */
}

void arm_divide(bool has_sign)
{
    arm_put(NOT_ZERO_SKIP | ARM_T1);
    arm_put(DIVIDED_BY_ZERO);
    if (has_sign) {
        arm_put(0x93407C00U | ARM_T1 << 5 | ARM_T1); /* sxtw x9, w9 */
    }
    put_long(0xAA008000U, ARM_T2, ARM_A, ARM_D); /* orr x10, x0, x2, lsl #32 */
    put_long(has_sign ? 0x9AC00C00U : 0x9AC00800U, ARM_T3, ARM_T2, ARM_T1);
    arm_put(0x9B008000U | ARM_T1 << 16 | ARM_T2 << 10 | ARM_T3 << 5 | ARM_T2); /* msub: the rest */
    arm_move(ARM_A, ARM_T3);
    arm_move(ARM_D, ARM_T2);
}

/* ---- Shifting ---- */

/* AArch64 looks at 5 bits of the count too, or at 6 if it works on 64. */
void arm_shift_by_c(uint32_t to, uint32_t from, enum arm_shift kind)
{
    put_long(0x1AC02000U | (uint32_t)kind << 10, to, from, ARM_C);
    a64_want_flags(to);
}

/* Both go in one register of 64 bits. */
void arm_double_shift_by_c(uint32_t from, uint32_t other, enum arm_shift kind)
{
    const bool is_left = kind == ARM_LSL;

    /* orr x9, ..., lsl #32 */
    put_long(0xAA008000U, ARM_T1, is_left ? other : from, is_left ? from : other);
    arm_operate_number(ARM_AND, false, ARM_T2, ARM_C, 31, ARM_T2);
    put_long(is_left ? 0x9AC02000U : 0x9AC02400U, ARM_T1, ARM_T1, ARM_T2);
    if (is_left) {
        arm_put(0xD360FC00U | ARM_T1 << 5 | ARM_T1); /* lsr x9, x9, #32 */
    } else {
        arm_operate(ARM_MOV, false, ARM_T1, 0, ARM_T1); /* clears the higher half */
    }
}

/* ---- Going elsewhere ---- */

void arm_call(struct value to)
{
    put_distance(0x94000000U, to);
}

void arm_go(uint32_t to, bool is_call)
{
    arm_put((is_call ? 0xD63F0000U : 0xD61F0000U) | to << 5);
}

void arm_return(void)
{
    arm_put(0xD65F03C0U);
}
