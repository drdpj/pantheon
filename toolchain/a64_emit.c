/* AArch64: instructions, and numbers in them. Everything here works on words, and AArch64 then
   clears the higher half of a register. So each register is always a whole address too. */
#include "a64.h"

enum {
    SETS_FLAGS = 1U << 29,
    SUBTRACTS = 1U << 30,
    INVERTS = 1U << 21,
    MOVED_UP = 1U << 22, /* a number by 12 bits */
    LOGIC_NUMBER = 0x12000000U,
    ADD_NUMBER = 0x11000000U,
    BRANCH = 0x54000000U,
    JUMP = 0x14000000U,
    TWO_AHEAD = 2U << 5,
};

/* These don't set the flags on AArch64. If something wants them, they are from this register. */
static uint32_t waiting = NO_REGISTER;

void arm_put(uint32_t instruction)
{
    put_number(instruction, WORD);
}

/* ---- Flags ---- */

static void test(uint32_t number)
{
    arm_put(0x6A00001FU | number << 16 | number << 5);
}

/* The flags should be as after something that gave this result. */
void a64_want_flags(uint32_t from)
{
    if (from == ARM_T1 || from == ARM_T2 || from == ARM_T3) {
        test(from); /* it may soon have something else */
    } else {
        waiting = from;
    }
}

/* Most instructions of x86 set the flags again, so what was waiting isn't needed then. */
void a64_settle_flags(const struct instruction *next_one)
{
    void (*const encode)(const struct instruction *) = next_one->opcode->encode;
    const bool sets_them = encode == encode_arithmetic || encode == encode_test ||
                           encode == encode_step || encode == encode_shift ||
                           encode == encode_multiply || encode == encode_jump ||
                           encode == encode_return;

    if (waiting != NO_REGISTER && !sets_them) {
        test(waiting);
    }
    waiting = NO_REGISTER;
}

/* ---- Numbers in an instruction ---- */

/* An addition can have 12 bits, which can be moved up by 12. */
static bool find_number(uint32_t number, uint32_t *bits)
{
    if (number <= 0xFFF) {
        *bits = number << 10;
        return true;
    }
    *bits = MOVED_UP | (number >> 12) << 10;
    return (number & 0xFF000FFF) == 0;
}

/* Turns the lowest "size" bits round to the right. The others are 0. */
static uint32_t turn_round(uint32_t number, uint32_t by, uint32_t size)
{
    const uint32_t all = UINT32_MAX >> (32 - size);

    return by == 0 ? number : ((number >> by) | (number << (size - by))) & all;
}

/* Finds how a piece of a number is a row of 1 bits, turned round. */
static bool find_row(uint32_t piece, uint32_t size, uint32_t *bits)
{
    uint32_t ones = 0;

    for (uint32_t rest = piece; rest != 0; rest &= rest - 1) {
        ones++;
    }

    if (ones == 0 || ones == size) {
        return false;
    }
    for (uint32_t by = 0; by < size; by++) {
        if (turn_round(UINT32_MAX >> (32 - ones), by, size) == piece) {
            /* The size is in the same 6 bits as how many there are. */
            *bits = by << 16 | ((0 - (size * 2)) & 0x3F) << 10 | (ones - 1) << 10;
            return true;
        }
    }
    return false;
}

/* "and" and its like can have such a row, repeated to fill the word. */
static bool find_mask(uint32_t number, uint32_t *bits)
{
    uint32_t size = 32;

    while (size > 2 &&
           (number << (32 - (size / 2))) == (number >> (size / 2) << (32 - (size / 2)))) {
        size /= 2;
    }
    return find_row(number & (UINT32_MAX >> (32 - size)), size, bits);
}

/* ---- Two registers ---- */

static const uint32_t codes[] = {
    [ARM_AND] = 0x0A000000U,           [ARM_EOR] = 0x4A000000U, [ARM_SUB] = 0x4B000000U,
    [ARM_ADD] = 0x0B000000U,           [ARM_ADC] = 0x1A000000U, [ARM_SBC] = 0x5A000000U,
    [ARM_TST] = 0x0A000000U,           [ARM_CMP] = 0x4B000000U, [ARM_CMN] = 0x0B000000U,
    [ARM_ORR] = 0x2A000000U,           [ARM_MOV] = 0x2A000000U, [ARM_BIC] = 0x0A000000U | INVERTS,
    [ARM_MVN] = 0x2A000000U | INVERTS,
};

static bool has_no_flags(enum arm_operation operation)
{
    return operation == ARM_ORR || operation == ARM_EOR || operation == ARM_MOV ||
           operation == ARM_MVN;
}

void arm_operate_shifted(enum arm_operation operation, bool sets_flags, uint32_t to, uint32_t first,
                         uint32_t second, enum arm_shift shift, uint32_t by)
{
    uint32_t code = codes[operation] | (uint32_t)shift << 22 | by << 10;

    if (operation == ARM_TST || operation == ARM_CMP || operation == ARM_CMN) {
        to = A64_ZERO;
    } else if (operation == ARM_MOV || operation == ARM_MVN) {
        first = A64_ZERO;
    }
    if (sets_flags && !has_no_flags(operation)) {
        code |= operation == ARM_AND || operation == ARM_TST || operation == ARM_BIC
                    ? SETS_FLAGS | SUBTRACTS
                    : SETS_FLAGS;
    }
    arm_put(code | second << 16 | first << 5 | to);
    if (sets_flags && has_no_flags(operation)) {
        a64_want_flags(to);
    }
}

void arm_operate(enum arm_operation operation, bool sets_flags, uint32_t to, uint32_t first,
                 uint32_t second)
{
    arm_operate_shifted(operation, sets_flags, to, first, second, ARM_LSL, 0);
}

/* ---- A register and a number ---- */

static bool add_with_number(enum arm_operation operation, bool sets_flags, uint32_t to,
                            uint32_t first, uint32_t number)
{
    bool subtracts = operation == ARM_SUB || operation == ARM_CMP;
    uint32_t bits = 0;

    if (operation != ARM_ADD && operation != ARM_CMN && !subtracts) {
        return false;
    }
    /* The flags are the same if the opposite is subtracted, but for 0, which always fits. */
    if (!find_number(number, &bits)) {
        if (!find_number(0 - number, &bits)) {
            return false;
        }
        subtracts = !subtracts;
    }
    to = operation == ARM_CMP || operation == ARM_CMN ? A64_ZERO : to;
    arm_put(ADD_NUMBER | (subtracts ? SUBTRACTS : 0) | (sets_flags ? SETS_FLAGS : 0) | bits |
            first << 5 | to);
    return true;
}

static bool mask_with_number(enum arm_operation operation, bool sets_flags, uint32_t to,
                             uint32_t first, uint32_t number)
{
    const bool is_and = operation == ARM_AND || operation == ARM_TST || operation == ARM_BIC;
    uint32_t code = LOGIC_NUMBER;
    uint32_t bits = 0;

    if ((!is_and && operation != ARM_ORR && operation != ARM_EOR) ||
        !find_mask(operation == ARM_BIC ? ~number : number, &bits)) {
        return false;
    }
    if (is_and) {
        code |= sets_flags ? SETS_FLAGS | SUBTRACTS : 0;
    } else {
        code |= operation == ARM_ORR ? SETS_FLAGS : SUBTRACTS;
    }
    arm_put(code | bits | first << 5 | (operation == ARM_TST ? (uint32_t)A64_ZERO : to));
    if (sets_flags && !is_and) {
        a64_want_flags(to);
    }
    return true;
}

void arm_operate_number(enum arm_operation operation, bool sets_flags, uint32_t to, uint32_t first,
                        uint32_t number, uint32_t spare)
{
    if (add_with_number(operation, sets_flags, to, first, number) ||
        mask_with_number(operation, sets_flags, to, first, number)) {
        return;
    }
    if (number == 0) {
        spare = A64_ZERO;
    } else {
        arm_load_plain(spare, number);
    }
    if (operation == ARM_RSB) { /* the other way round */
        const uint32_t second = first;

        arm_operate(ARM_SUB, sets_flags, to, spare, second);
    } else {
        arm_operate(operation, sets_flags, to, first, spare);
    }
}

/* ---- Loading ---- */

/* 31 is the stack pointer here, which only an addition can have. */
void arm_move(uint32_t to, uint32_t from)
{
    if (to == from) {
        return;
    }
    if (to == ARM_STACK || from == ARM_STACK) {
        arm_put(ADD_NUMBER | from << 5 | to);
    } else {
        arm_operate(ARM_MOV, false, to, 0, from);
    }
}

void arm_load_plain(uint32_t to, uint32_t number)
{
    const uint32_t high = number >> 16;
    const uint32_t low = number & 0xFFFF;

    if (high == 0xFFFF) {
        arm_put(0x12800000U | (~low & 0xFFFF) << 5 | to);
    } else if (low == 0 && high != 0) {
        arm_put(0x52A00000U | high << 5 | to);
    } else {
        arm_put(0x52800000U | low << 5 | to);
        if (high != 0) {
            arm_put(0x72A00000U | high << 5 | to);
        }
    }
}

void arm_load_number(uint32_t to, struct value value)
{
    uint32_t pair[2];

    if (value.symbol == NO_SYMBOL) {
        arm_load_plain(to, value.extra);
        return;
    }
    a64_split(pair, value.extra);
    put_split(0x52800000U | pair[0] | to, 0x72A00000U | pair[1] | to, value);
}

void arm_add_number(uint32_t to, uint32_t from, uint32_t number)
{
    const bool is_less = number > 0x7FFFFFFF;
    const uint32_t code = ADD_NUMBER | (is_less ? SUBTRACTS : 0);
    const uint32_t size = is_less ? 0 - number : number;

    if (size > 0xFFFFFF) {
        arm_load_plain(A64_SPARE, number);
        /* This one can have the stack pointer. */
        arm_put(0x0B204000U | A64_SPARE << 16 | from << 5 | to);
        return;
    }
    if (size > 0xFFF) {
        arm_put(code | MOVED_UP | (size >> 12) << 10 | from << 5 | to);
        from = to;
    }
    if ((size & 0xFFF) != 0) {
        arm_put(code | (size & 0xFFF) << 10 | from << 5 | to);
    } else if (size == 0) {
        arm_move(to, from);
    }
}

void arm_put_numbers(bool is_reached, uint32_t most)
{
    (void)is_reached;
    (void)most;
}

/* ---- Jumps ---- */

void arm_jump(enum arm_condition condition, struct value to)
{
    put_distance(condition == ARM_ALWAYS ? JUMP : BRANCH | (uint32_t)condition, to);
}

void arm_skip(enum arm_condition condition)
{
    arm_put(BRANCH | TWO_AHEAD | (uint32_t)condition);
}
