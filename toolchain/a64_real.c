/* AArch64: real numbers. */
#include "a64.h"

void real_operate(enum real_operation operation, uint32_t to, uint32_t a, uint32_t b)
{
    static const uint32_t codes[] = {
        [REAL_ADD] = 0x1E602800U,
        [REAL_MULTIPLY] = 0x1E600800U,
        [REAL_SUBTRACT] = 0x1E603800U,
        [REAL_DIVIDE] = 0x1E601800U,
    };

    arm_put(codes[operation] | b << 16 | a << 5 | to);
}

/* One that has a register to read, and one for the result. */
static void convert(uint32_t code, uint32_t to, uint32_t from)
{
    arm_put(code | from << 5 | to);
}

void real_move(uint32_t to, uint32_t from)
{
    convert(0x1E604000U, to, from);
}

void real_negate(uint32_t number)
{
    convert(0x1E614000U, number, number);
}

void real_compare(uint32_t a, uint32_t b)
{
    arm_put(0x1E602000U | b << 16 | a << 5);
}

/* ---- Memory ---- */

void real_load(uint32_t to, struct arm_place from, bool is_double)
{
    a64_transfer(is_double ? 0xFC400000U : 0xBC400000U, is_double ? 8 : 4, to, from);
    if (!is_double) {
        convert(0x1E22C000U, to, to);
    }
}

void real_store(uint32_t from, struct arm_place to, bool is_double)
{
    if (!is_double) {
        convert(0x1E624000U, REAL_T1, from);
        from = REAL_T1;
    }
    a64_transfer(is_double ? 0xFC000000U : 0xBC000000U, is_double ? 8 : 4, from, to);
}

/* ---- Whole numbers ---- */

void real_from_word(uint32_t to, uint32_t from)
{
    convert(0x1E620000U, to, from);
}

/* What is after the point goes. */
void real_to_word(uint32_t to, uint32_t from)
{
    convert(0x1E780000U, to, from);
}

void real_from_long(uint32_t to, const struct operand *from, bool has_sign)
{
    a64_transfer(0xF8400000U, 8, ARM_T1, arm_find(from, ARM_T1, 1024, WORD));
    convert(has_sign ? 0x9E620000U : 0x9E630000U, to, ARM_T1);
}

void real_store_long(uint32_t from, const struct operand *to, bool has_sign)
{
    convert(has_sign ? 0x9E780000U : 0x9E790000U, ARM_T1, from);
    a64_transfer(0xF8000000U, 8, ARM_T1, arm_find(to, ARM_T2, 1024, WORD));
}
