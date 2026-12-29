/* 32-bit ARM: multiplying, dividing, shifting, and going elsewhere. ARMv6 can't divide, so there is
   a procedure for that: v6_target.c. */
#include "v6.h"

enum {
    CARRY = 0x20000000,
};

void arm_turn_carry(void)
{
    arm_put(0xE10F0000U | ARM_T3 << 12); /* mrs lr, cpsr */
    arm_operate_number(ARM_EOR, false, ARM_T3, ARM_T3, CARRY, ARM_T3);
    arm_put(0xE128F000U | ARM_T3); /* msr cpsr_f, lr */
}

void arm_multiply(uint32_t to, uint32_t a, uint32_t b)
{
    arm_put(0xE0000090U | to << 16 | b << 8 | a);
}

void arm_multiply_long(uint32_t by, bool has_sign)
{
    arm_put((has_sign ? 0xE0C00090U : 0xE0800090U) | ARM_D << 16 | ARM_A << 12 | by << 8 | ARM_A);
}

void arm_divide(bool has_sign)
{
    arm_call_help(has_sign ? HELP_DIVIDE_SIGNED : HELP_DIVIDE_UNSIGNED);
}

/* ---- Shifting ---- */

/* x86 only looks at 5 bits of cl. */
static void find_count(uint32_t to)
{
    arm_operate_number(ARM_AND, false, to, ARM_C, 31, to);
}

static void shift(bool sets_flags, uint32_t to, uint32_t from, enum arm_shift kind, uint32_t by)
{
    arm_put(0xE1A00010U | (sets_flags ? 1U << 20 : 0) | to << 12 | by << 8 | (uint32_t)kind << 5 |
            from);
}

void arm_shift_by_c(uint32_t to, uint32_t from, enum arm_shift kind)
{
    find_count(ARM_T2);
    shift(true, to, from, kind, ARM_T2);
}

void arm_double_shift_by_c(uint32_t from, uint32_t other, enum arm_shift kind)
{
    find_count(ARM_T2);
    shift(false, ARM_T1, from, kind, ARM_T2);
    /* A shift by 32 gives 0, which is right if cl has 0. */
    arm_operate_number(ARM_RSB, false, ARM_T2, ARM_T2, 32, ARM_T2);
    shift(false, ARM_T2, other, kind == ARM_LSL ? ARM_LSR : ARM_LSL, ARM_T2);
    arm_operate(ARM_ORR, false, ARM_T1, ARM_T1, ARM_T2);
}

/* ---- Going elsewhere ---- */

void arm_call(struct value to)
{
    put_distance(0xEB000000U, to);
}

void arm_go(uint32_t to, bool is_call)
{
    arm_put((is_call ? 0xE12FFF30U : 0xE12FFF10U) | to);
}

void arm_return(void)
{
    arm_go(ARM_LINK, false);
}
