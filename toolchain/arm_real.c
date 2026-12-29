/* The x87's stack in the registers for real numbers.

   The x87 has a stack of 8 registers, and each instruction works on what is on top. ARM has plain
   registers. But the depth of the stack is known at every instruction, so st(0) is always some
   register, and the bottom of the stack is d0.

   Where code comes together, a label has the depth that a jump to it had. A procedure's result is
   in st(0), and so in d0. The assembler can't see which procedures have one, so if something is
   wanted from an empty stack after a call, that must be it.

   The x87 has 64 bits of precision until a number is stored, and ARM always 53. */
#include "arm.h"

#include <stdlib.h>

static uint32_t depth;
static bool may_have_result; /* there was a call */
static bool is_unknown;      /* the code before this doesn't go on */

/* The depth at each label that a jump went to, and 1 more. */
static uint32_t *depths;
static uint32_t depth_room;

/* ---- The stack ---- */

uint32_t real_register(uint32_t number)
{
    if (depth == 0 && number == 0 && may_have_result) {
        depth = 1;
        may_have_result = false;
    }
    if (number >= depth) {
        stop("there is nothing in %%st(%u) here", (unsigned)number);
    }
    return depth - 1 - number;
}

uint32_t real_push(void)
{
    if (depth == REAL_MOST) {
        stop("there are too many real numbers at once");
    }
    return depth++;
}

void real_pop(void)
{
    (void)real_register(0);
    depth--;
}

static uint32_t *depth_at(int32_t label)
{
    while (depth_room <= (uint32_t)label) {
        depths = make_room(depths, depth_room, &depth_room, sizeof *depths);
    }
    return &depths[label];
}

void real_note_jump(struct value to)
{
    if (to.symbol != NO_SYMBOL) {
        uint32_t *const there = depth_at(to.symbol);

        *there = *there > depth + 1 ? *there : depth + 1;
    }
}

void real_note_end(void)
{
    is_unknown = true;
    may_have_result = false;
}

void real_note_label(int32_t label)
{
    const uint32_t known = *depth_at(label);

    if (is_unknown) {
        depth = known != 0 ? known - 1 : 0;
    } else if (known > depth + 1) {
        depth = known - 1;
    }
    is_unknown = false;
}

/* A called procedure can change every one of these registers. */
void real_note_call(void)
{
    if (depth != 0) {
        stop("there is a real number in a register during a call");
    }
    may_have_result = true;
}

/* ---- Moving ---- */

static void load(uint32_t to, const struct operand *from, bool is_double)
{
    real_load(to, arm_find(from, ARM_T2, 1024, WORD), is_double);
}

static void store(uint32_t from, const struct operand *to, bool is_double)
{
    real_store(from, arm_find(to, ARM_T2, 1024, WORD), is_double);
}

/* ---- Arithmetic ---- */

/* The x87's codes have the operation in their field, and two pairs of those have the numbers in the
   other order. */
static void operate(uint32_t field, uint32_t to, uint32_t a, uint32_t b)
{
    static const enum real_operation operations[] = {
        [4] = REAL_SUBTRACT,
        [5] = REAL_SUBTRACT,
        [6] = REAL_DIVIDE,
        [7] = REAL_DIVIDE,
    };

    const bool is_other_way = field == 5 || field == 7;

    if (field == 2 || field == 3) {
        stop("this comparison isn't for ARM here");
    }
    real_operate(field == 1 ? REAL_MULTIPLY : operations[field], to, is_other_way ? b : a,
                 is_other_way ? a : b);
}

void encode_float_memory(const struct instruction *it)
{
    const struct operand *const place = &it->operands[0];
    const uint32_t code = it->opcode->code;
    const uint32_t field = it->opcode->field;
    const bool is_double = (code & 4) != 0;

    if (convert_leaves_out(it) || (code == 0xD8 && field == 0 && convert_makes_unsigned())) {
        return;
    }
    if (code == 0xD8 || code == 0xDC) {
        const uint32_t top = real_register(0);

        load(REAL_T1, place, is_double);
        operate(field, top, top, REAL_T1);
    } else if ((code == 0xD9 || code == 0xDD) && field == 0) {
        load(real_push(), place, is_double);
    } else if ((code == 0xD9 || code == 0xDD) && field <= 3) {
        store(real_register(0), place, is_double);
        if (field == 3) {
            real_pop();
        }
    } else if (code == 0xD9) {
        convert_note_control(it);
    } else if (code == 0xDB && field > 3) {
        stop("a long double is only for x86");
    } else if (field == 0 || field == 5) {
        convert_to_real(it);
    } else {
        convert_to_whole(it);
    }
}

/* fld, fstp and fxch with another register, and fchs. */
void encode_float_register(const struct instruction *it)
{
    const uint32_t other = it->count != 0 ? it->operands[0].number : it->opcode->field;

    switch (it->opcode->code) {
    case 0xD9C0: {
        const uint32_t from = real_register(other);

        real_move(real_push(), from);
        break;
    }
    case 0xDDD8:
        if (other != 0) {
            real_move(real_register(other), real_register(0));
        }
        real_pop();
        break;
    case 0xD9C8:
        real_move(REAL_T1, real_register(0));
        real_move(real_register(0), real_register(other));
        real_move(real_register(other), REAL_T1);
        break;
    default:
        real_negate(real_register(0));
        break;
    }
}

/* st(other) and st(0), which is taken off the stack. The result goes to the other one. */
void encode_float_pair(const struct instruction *it)
{
    const uint32_t code = it->opcode->code;
    uint32_t number = it->opcode->field;

    for (uint32_t i = 0; i < it->count; i++) {
        number = it->operands[i].number != 0 ? it->operands[i].number : number;
    }
    /* After a call the result is on top, and what is below it is known. */
    const uint32_t top = real_register(0);
    const uint32_t other = real_register(number);
    if (code == 0xDFE8) {
        real_compare(top, other);
        arm_flags = FLAGS_REAL;
    } else {
        /* The field is in these bits. For the last four it is st(0) that comes first in the even
           ones. */
        operate((code >> 3) & 7, other, top, other);
    }
    real_pop();
}

void encode_float_status(const struct instruction *it)
{
    stop("there is no %s for ARM here", it->opcode->name);
}
