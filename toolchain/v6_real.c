/* 32-bit ARM: real numbers, with VFPv2. */
#include "v6.h"

enum {
    IS_AHEAD = 1U << 23,
    IS_DOUBLE = 1U << 8,
    TOP = 0x41F00000, /* the higher half of 2 to the power of 32, as a double */
};

void real_operate(enum real_operation operation, uint32_t to, uint32_t a, uint32_t b)
{
    static const uint32_t codes[] = {
        [REAL_ADD] = 0xEE300B00U,
        [REAL_MULTIPLY] = 0xEE200B00U,
        [REAL_SUBTRACT] = 0xEE300B40U,
        [REAL_DIVIDE] = 0xEE800B00U,
    };

    arm_put(codes[operation] | a << 16 | to << 12 | b);
}

void real_move(uint32_t to, uint32_t from)
{
    arm_put(0xEEB00B40U | to << 12 | from);
}

void real_negate(uint32_t number)
{
    arm_put(0xEEB10B40U | number << 12 | number);
}

void real_compare(uint32_t a, uint32_t b)
{
    arm_put(0xEEB40B40U | a << 12 | b);
    arm_put(0xEEF1FA10U); /* and gets the flags from there */
}

/* ---- Memory ---- */

static void transfer(uint32_t code, uint32_t number, bool is_double, struct arm_place place)
{
    const bool is_ahead = place.offset >= 0;
    const uint32_t offset = is_ahead ? (uint32_t)place.offset : 0 - (uint32_t)place.offset;

    arm_put(code | (is_ahead ? IS_AHEAD : 0) | (is_double ? IS_DOUBLE : 0) | place.base << 16 |
            number << 12 | (offset / WORD));
}

/* A single number goes to the lower half of the register first. */
void real_load(uint32_t to, struct arm_place from, bool is_double)
{
    transfer(0xED100A00U, to, is_double, from);
    if (!is_double) {
        arm_put(0xEEB70AC0U | to << 12 | to); /* vcvt.f64.f32 */
    }
}

void real_store(uint32_t from, struct arm_place to, bool is_double)
{
    if (!is_double) {
        arm_put(0xEEB70BC0U | REAL_T1 << 12 | from); /* vcvt.f32.f64 */
        from = REAL_T1;
    }
    transfer(0xED000A00U, from, is_double, to);
}

/* ---- Whole numbers ---- */

/* s0 is the lower half of d0, and so on. */
static void put_word(uint32_t to_real, uint32_t from)
{
    arm_put(0xEE000A10U | to_real << 16 | from << 12);
}

static void get_word(uint32_t to, uint32_t from_real)
{
    arm_put(0xEE100A10U | from_real << 16 | to << 12);
}

/* Makes a double of the word in a register's own lower half. */
static void convert_word(uint32_t number, bool has_sign)
{
    arm_put((has_sign ? 0xEEB80BC0U : 0xEEB80B40U) | number << 12 | number);
}

void real_from_word(uint32_t to, uint32_t from)
{
    put_word(to, from);
    convert_word(to, true);
}

void real_to_word(uint32_t to, uint32_t from)
{
    arm_put(0xEEBD0BC0U | REAL_T1 << 12 | from); /* vcvt.s32.f64 */
    get_word(to, REAL_T1);
}

void real_from_long(uint32_t to, const struct operand *from, bool has_sign)
{
    struct arm_place place = arm_find(from, ARM_T2, 4092, 1);

    arm_load(ARM_T1, place, WORD, false);
    place.offset += WORD;
    arm_load(ARM_T2, place, WORD, false);
    put_word(to, ARM_T2);
    convert_word(to, has_sign);
    put_word(REAL_T1, ARM_T1);
    convert_word(REAL_T1, false);
    arm_load_plain(ARM_T1, 0);
    arm_load_plain(ARM_T2, TOP);
    arm_put(0xEC400B10U | ARM_T2 << 16 | ARM_T1 << 12 | REAL_T2); /* vmov d6, r3, r12 */
    arm_put(0xEE200B00U | to << 16 | to << 12 | REAL_T2);         /* vmul.f64 */
    arm_put(0xEE300B00U | to << 16 | to << 12 | REAL_T1);         /* vadd.f64 */
}

void real_store_long(uint32_t from, const struct operand *to, bool has_sign)
{
    real_move(REAL_T1, from);
    arm_call_help(has_sign ? HELP_TO_SIGNED : HELP_TO_UNSIGNED);
    struct arm_place place = arm_find(to, ARM_T3, 4092, 1);

    arm_store(ARM_T1, place, WORD);
    place.offset += WORD;
    arm_store(ARM_T2, place, WORD);
}
