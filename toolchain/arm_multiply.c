/* Multiplying, dividing and shifting. */
#include "arm.h"

/* The fields of x86's instructions: as_table.c. */
enum {
    FIELD_NOT = 2,
    FIELD_NEGATE = 3,
    FIELD_MULTIPLY = 4,
    FIELD_DIVIDE = 6,
    FIELD_DIVIDE_SIGNED = 7,
    SHIFT_LEFT = 4,
    SHIFT_RIGHT = 5,
};

/* ---- Multiplying ---- */

/* The result has 64 bits, in edx and eax. */
static void multiply_long(const struct instruction *it, const struct operand *by, bool has_sign)
{
    if (it->size != WORD) {
        stop("only words can be multiplied to twice as many bits here");
    }
    arm_multiply_long(arm_read(by, WORD, ARM_T1), has_sign);
}

/* imul has one, two or three operands. The last one gets the result. */
void encode_multiply(const struct instruction *it)
{
    const struct operand *const last = &it->operands[it->count - 1];

    arm_flags = FLAGS_NONE;
    if (it->count == 1) {
        multiply_long(it, last, true);
        return;
    }
    if (last->kind != OPERAND_REGISTER || it->size == BYTE) {
        stop("the result of imul must be in a whole register");
    }
    const uint32_t first = arm_read(&it->operands[0], it->size, ARM_T1);
    const uint32_t second =
        it->count == 3 ? arm_read(&it->operands[1], it->size, ARM_T2) : arm_register(last);
    arm_multiply(arm_register(last), first, second);
}

/* Those with one operand. */
void encode_one(const struct instruction *it)
{
    const struct operand *const what = &it->operands[0];
    const uint32_t field = it->opcode->field;

    if (it->count != 1) {
        stop("%s has one operand", it->opcode->name);
    }
    if (field == FIELD_NOT) {
        encode_not(it);
        return;
    }
    if (field == FIELD_NEGATE) {
        encode_negate(it);
        return;
    }
    arm_flags = FLAGS_NONE;
    if (field == FIELD_MULTIPLY) {
        multiply_long(it, what, false);
        return;
    }
    if (it->size != WORD) {
        stop("%s is only for words here", it->opcode->name);
    }
    arm_move(ARM_T1, arm_read(what, WORD, ARM_T1));
    arm_divide(field == FIELD_DIVIDE_SIGNED);
}

/* ---- Shifting ---- */

static enum arm_shift kind_of(uint32_t field)
{
    if (field == SHIFT_LEFT) {
        return ARM_LSL;
    }
    return field == SHIFT_RIGHT ? ARM_LSR : ARM_ASR;
}

/* By a number, or by cl. With one operand it is by 1. */
void encode_shift(const struct instruction *it)
{
    const struct operand *const what = &it->operands[it->count - 1];
    const enum arm_shift kind = kind_of(it->opcode->field);
    uint32_t from = arm_read(what, it->size, ARM_T1);
    const uint32_t to = what->kind == OPERAND_REGISTER && it->size == WORD ? from : ARM_T1;

    if (it->size != WORD && kind != ARM_LSL) {
        arm_widen(ARM_T1, from, it->size, kind == ARM_ASR);
        from = ARM_T1;
    }
    if (it->count == 1 || it->operands[0].kind == OPERAND_NUMBER) {
        const uint32_t by = it->count == 1 ? 1 : it->operands[0].value.extra & 31;

        arm_operate_shifted(ARM_MOV, true, to, 0, from, kind, by);
    } else {
        if (arm_register(&it->operands[0]) != ARM_C || it->operands[0].size != BYTE) {
            stop("only cl can say how far to shift");
        }
        arm_shift_by_c(to, from, kind);
    }
    if (to == ARM_T1) {
        arm_write(what, it->size, ARM_T1, ARM_T2);
    }
    arm_flags = it->size == WORD ? FLAGS_LOGIC : FLAGS_NONE;
}

/* shld and shrd fill what is shifted from another register. With two operands it is by cl. */
void encode_double_shift(const struct instruction *it)
{
    const struct operand *const what = &it->operands[it->count - 1];
    const uint32_t other = arm_register(&it->operands[it->count - 2]);
    const enum arm_shift kind = it->opcode->code == 0xA4 ? ARM_LSL : ARM_LSR;
    const enum arm_shift back = kind == ARM_LSL ? ARM_LSR : ARM_LSL;
    const uint32_t from = arm_read(what, WORD, ARM_T1);

    arm_flags = FLAGS_NONE;
    if (it->operands[0].kind == OPERAND_NUMBER) {
        const uint32_t by = it->operands[0].value.extra & 31;

        if (by == 0) {
            return;
        }
        arm_operate_shifted(ARM_MOV, false, ARM_T1, 0, from, kind, by);
        arm_operate_shifted(ARM_ORR, false, ARM_T1, ARM_T1, other, back, 32 - by);
    } else {
        arm_double_shift_by_c(from, other, kind);
    }
    arm_write(what, WORD, ARM_T1, ARM_T2);
}
