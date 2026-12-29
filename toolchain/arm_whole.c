/* Arithmetic with whole numbers.

   ARM only has it for words. For fewer bits, both numbers go to the top of a word, so that the
   flags are right, and the result comes down again. */
#include "arm.h"

/* The field of x86's instructions, which is also their order in as_table.c. */
enum {
    X86_ADD,
    X86_OR,
    X86_ADC,
    X86_SBB,
    X86_AND,
    X86_SUB,
    X86_XOR,
    X86_CMP,
};

static const struct {
    enum arm_operation operation;
    enum arm_flags flags;
    enum arm_flags wants;
} operations[] = {
    [X86_ADD] = {ARM_ADD, FLAGS_SUM, FLAGS_NONE},
    [X86_OR] = {ARM_ORR, FLAGS_LOGIC, FLAGS_NONE},
    [X86_ADC] = {ARM_ADC, FLAGS_SUM, FLAGS_SUM},
    [X86_SBB] = {ARM_SBC, FLAGS_DIFFERENCE, FLAGS_DIFFERENCE},
    [X86_AND] = {ARM_AND, FLAGS_LOGIC, FLAGS_NONE},
    [X86_SUB] = {ARM_SUB, FLAGS_DIFFERENCE, FLAGS_NONE},
    [X86_XOR] = {ARM_EOR, FLAGS_LOGIC, FLAGS_NONE},
    [X86_CMP] = {ARM_CMP, FLAGS_DIFFERENCE, FLAGS_NONE},
};

static void check_count(const struct instruction *it, uint32_t count)
{
    if (it->count != count) {
        stop("%s has %u operands here", it->opcode->name, (unsigned)it->count);
    }
}

static bool has_result(enum arm_operation operation)
{
    return operation != ARM_CMP && operation != ARM_TST;
}

/* Does an operation with two operands, for words. */
static void operate_words(const struct instruction *it, enum arm_operation operation)
{
    const struct operand *const from = &it->operands[0];
    const struct operand *const to = &it->operands[1];
    const bool is_memory = to->kind == OPERAND_MEMORY;
    struct arm_place place = {0};
    uint32_t left = ARM_T1;

    if (is_memory) {
        place = arm_find(to, ARM_T3, 4096, 1);
        arm_load(ARM_T1, place, WORD, false);
    } else {
        left = arm_read(to, WORD, ARM_T1);
    }
    const uint32_t result = has_result(operation) ? left : 0;
    if (from->kind == OPERAND_NUMBER && from->value.symbol == NO_SYMBOL) {
        arm_operate_number(operation, true, result, left, from->value.extra, ARM_T2);
    } else {
        arm_operate(operation, true, result, left, arm_read(from, WORD, ARM_T2));
    }
    if (!has_result(operation)) {
        return;
    }
    if (is_memory) {
        arm_store(ARM_T1, place, WORD);
    } else {
        arm_move(arm_register(to), result);
    }
}

/* The same for 8 or 16 bits. */
static void operate_parts(const struct instruction *it, enum arm_operation operation)
{
    const struct operand *const from = &it->operands[0];
    const struct operand *const to = &it->operands[1];
    const uint32_t shift = 32 - (it->size * 8);

    if (operation == ARM_ADC || operation == ARM_SBC) {
        stop("%s is only for words here", it->opcode->name);
    }
    const uint32_t left = arm_read(to, it->size, ARM_T1);
    arm_operate_shifted(ARM_MOV, false, ARM_T1, 0, left, ARM_LSL, shift);
    const uint32_t result = has_result(operation) ? ARM_T1 : 0;
    if (from->kind == OPERAND_NUMBER) {
        arm_operate_number(operation, true, result, ARM_T1, from->value.extra << shift, ARM_T2);
    } else {
        const uint32_t right = arm_read(from, it->size, ARM_T2);

        arm_operate_shifted(operation, true, result, ARM_T1, right, ARM_LSL, shift);
    }
    if (has_result(operation)) {
        arm_operate_shifted(ARM_MOV, false, ARM_T1, 0, ARM_T1, ARM_LSR, shift);
        arm_write(to, it->size, ARM_T1, ARM_T2);
    }
}

static void operate(const struct instruction *it, enum arm_operation operation)
{
    check_count(it, 2);
    if (it->size == WORD) {
        operate_words(it, operation);
    } else {
        operate_parts(it, operation);
    }
}

void encode_arithmetic(const struct instruction *it)
{
    const uint32_t which = it->opcode->field;

    if (convert_leaves_out(it)) {
        return;
    }
    if ((which == X86_ADD || which == X86_SUB) && it->count == 2 && it->size == WORD &&
        it->operands[1].kind == OPERAND_REGISTER && arm_register(&it->operands[1]) == ARM_STACK) {
        encode_stack_change(it, operations[which].operation);
        return;
    }
    if (operations[which].wants != FLAGS_NONE) {
        arm_want_carry(operations[which].wants);
    }
    operate(it, operations[which].operation);
    arm_flags = operations[which].flags;
}

void encode_test(const struct instruction *it)
{
    operate(it, ARM_TST);
    arm_flags = FLAGS_LOGIC;
}

/* inc and dec leave x86's carry, and here it is lost. pcc never needs it after them. */
void encode_step(const struct instruction *it)
{
    struct instruction by_one = *it;

    check_count(it, 1);
    by_one.operands[1] = it->operands[0];
    by_one.operands[0] = (struct operand){
        .kind = OPERAND_NUMBER,
        .value = {.symbol = NO_SYMBOL, .extra = 1},
    };
    by_one.count = 2;
    operate(&by_one, it->opcode->field == 0 ? ARM_ADD : ARM_SUB);
    arm_flags = FLAGS_STEP;
}

/* ---- Those with one operand ---- */

void encode_negate(const struct instruction *it)
{
    const struct operand *const what = &it->operands[0];
    const uint32_t shift = 32 - (it->size * 8);
    uint32_t from = arm_read(what, it->size, ARM_T1);

    if (shift != 0) {
        arm_operate_shifted(ARM_MOV, false, ARM_T1, 0, from, ARM_LSL, shift);
        from = ARM_T1;
    }
    arm_operate_number(ARM_RSB, true, ARM_T1, from, 0, ARM_T2);
    if (shift != 0) {
        arm_operate_shifted(ARM_MOV, false, ARM_T1, 0, ARM_T1, ARM_LSR, shift);
    }
    arm_write(what, it->size, ARM_T1, ARM_T2);
    arm_flags = FLAGS_DIFFERENCE;
}

void encode_not(const struct instruction *it)
{
    const struct operand *const what = &it->operands[0];
    const uint32_t from = arm_read(what, it->size, ARM_T1);

    arm_operate(ARM_MVN, false, ARM_T1, 0, from);
    arm_write(what, it->size, ARM_T1, ARM_T2);
}
