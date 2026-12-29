/* x86's flags on ARM, and the jumps that look at them.

   ARM's instructions set flags too, but not always as x86's do. After a subtraction the carry means
   the opposite. After "and" and its like, x86 clears the carry and the overflow, and ARM leaves
   them. So this remembers which kind of instruction set the flags last. pcc never looks at flags
   that were set before a label. */
#include "arm.h"

enum {
    CARRY = 0x20000000,
};

enum arm_flags arm_flags;

void arm_want_carry(enum arm_flags wanted)
{
    if (arm_flags == wanted) {
        return;
    }
    if (arm_flags != FLAGS_SUM && arm_flags != FLAGS_DIFFERENCE) {
        stop("it isn't known what the carry is here");
    }
    arm_put(0xE10F0000U | ARM_T3 << 12); /* mrs lr, cpsr */
    arm_operate_number(ARM_EOR, false, ARM_T3, ARM_T3, CARRY, ARM_T3);
    arm_put(0xE128F000U | ARM_T3); /* msr cpsr_f, lr */
    arm_flags = wanted;
}

/* ---- What a jump needs ---- */

enum {
    KINDS = 16, /* of conditions, in the order of x86's codes */
    NEVER = 15,
};

/* One or two of ARM's conditions. Either can be enough, or both must be so. */
struct test {
    uint8_t first; /* and 1 more, so that 0 is one that isn't known */
    uint8_t second;
    bool needs_both;
};

#define ONE(a)       {(a) + 1, 0, false}
#define EITHER(a, b) {(a) + 1, (b) + 1, false}
#define BOTH(a, b)   {(a) + 1, (b) + 1, true}

/* The codes are 0 to 15 for o, no, b, ae, e, ne, be, a, s, ns, p, np, l, ge, le and g. */
static const struct test tests[][KINDS] = {
    [FLAGS_SUM] =
        {
            [2] = ONE(ARM_CS),
            [3] = ONE(ARM_CC),
            [4] = ONE(ARM_EQ),
            [5] = ONE(ARM_NE),
            [6] = EITHER(ARM_CS, ARM_EQ),
            [7] = BOTH(ARM_CC, ARM_NE),
            [8] = ONE(ARM_MI),
            [9] = ONE(ARM_PL),
            [12] = ONE(ARM_LT),
            [13] = ONE(ARM_GE),
            [14] = ONE(ARM_LE),
            [15] = ONE(ARM_GT),
        },
    [FLAGS_DIFFERENCE] =
        {
            [2] = ONE(ARM_CC),
            [3] = ONE(ARM_CS),
            [4] = ONE(ARM_EQ),
            [5] = ONE(ARM_NE),
            [6] = ONE(ARM_LS),
            [7] = ONE(ARM_HI),
            [8] = ONE(ARM_MI),
            [9] = ONE(ARM_PL),
            [12] = ONE(ARM_LT),
            [13] = ONE(ARM_GE),
            [14] = ONE(ARM_LE),
            [15] = ONE(ARM_GT),
        },
    [FLAGS_STEP] =
        {
            [4] = ONE(ARM_EQ),
            [5] = ONE(ARM_NE),
            [8] = ONE(ARM_MI),
            [9] = ONE(ARM_PL),
            [12] = ONE(ARM_LT),
            [13] = ONE(ARM_GE),
            [14] = ONE(ARM_LE),
            [15] = ONE(ARM_GT),
        },
    [FLAGS_LOGIC] =
        {
            [2] = ONE(NEVER),
            [3] = ONE(ARM_ALWAYS),
            [4] = ONE(ARM_EQ),
            [5] = ONE(ARM_NE),
            [6] = ONE(ARM_EQ),
            [7] = ONE(ARM_NE),
            [8] = ONE(ARM_MI),
            [9] = ONE(ARM_PL),
            [12] = ONE(ARM_MI),
            [13] = ONE(ARM_PL),
            [14] = EITHER(ARM_EQ, ARM_MI),
            [15] = BOTH(ARM_NE, ARM_PL),
        },
    /* If one of the numbers is a NaN, x86 says that they are equal, less and "p", all at once. */
    [FLAGS_REAL] =
        {
            [2] = ONE(ARM_LT),
            [3] = ONE(ARM_GE),
            [4] = EITHER(ARM_EQ, ARM_VS),
            [5] = BOTH(ARM_NE, ARM_VC),
            [6] = ONE(ARM_LE),
            [7] = ONE(ARM_GT),
            [10] = ONE(ARM_VS),
            [11] = ONE(ARM_VC),
        },
};

/* The opposite of a condition has the next number, or the one before. */
static enum arm_condition opposite(uint32_t condition)
{
    return (enum arm_condition)(condition ^ 1);
}

void encode_branch(const struct instruction *it)
{
    const struct test *const test = &tests[arm_flags][it->opcode->code % KINDS];
    const struct value to = it->operands[0].value;

    if (it->count != 1 || it->operands[0].kind != OPERAND_MEMORY) {
        stop("%s must have one place to go to", it->opcode->name);
    }
    if (arm_flags == FLAGS_NONE || test->first == 0) {
        stop("it isn't known what %s means here", it->opcode->name);
    }
    if (test->first == NEVER + 1) {
        return;
    }
    if (test->needs_both) {
        arm_skip(opposite(test->first - 1U));
        arm_jump((enum arm_condition)(test->second - 1), to);
    } else {
        arm_jump((enum arm_condition)(test->first - 1), to);
        if (test->second != 0) {
            arm_jump((enum arm_condition)(test->second - 1), to);
        }
    }
    real_note_jump(to);
    convert_note_branch();
}
