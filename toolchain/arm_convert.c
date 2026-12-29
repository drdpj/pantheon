/* Whole numbers from real ones, and the other way.

   The x87 rounds as its control word says, and C wants what is after the point to go. So pcc
   changes that word before it stores a whole number, and puts it back after. ARM has an instruction
   that does what C wants, so none of that is needed.

   For an unsigned number of 64 bits pcc takes away 2 to the power of 63 first, has the x87 round
   down, and then turns the highest bit over. That would lose bits in a double. So those
   instructions are left out, and the number is made in one go.

   The other way, pcc reads an unsigned number as one with a sign, looks whether it is negative, and
   then adds 2 to the power of 64. That would round it twice. So if the addition comes just there,
   the number is read again, without a sign. */
#include "arm.h"

enum {
    ROUND_DOWN = 7, /* the higher byte of a control word for that */
    SET_CONTROL = 5,
    HALF_WORD = 0xDF, /* the code of those with 16 or 64 bits. The others have 32 */
    IS_LONG = 5,      /* the least field of those with 64 */
    USUAL_CONTROL = 0x37F,
};

static uint32_t last_byte; /* that was written to memory */
static bool is_unsigned;

/* How many instructions there have been, and at which of them a long number was last read. */
static uint32_t instructions;
static uint32_t long_at = UINT32_MAX / 2; /* none yet */
static uint32_t branch_at;
static struct operand long_from;

/* ---- To real numbers ---- */

void convert_to_real(const struct instruction *it)
{
    const uint32_t to = real_push();
    const bool is_short = it->opcode->code == HALF_WORD;

    if (it->opcode->field >= IS_LONG) {
        real_from_long(to, &it->operands[0], true);
        long_from = it->operands[0];
        long_at = instructions;
        return;
    }
    arm_load(ARM_T1, arm_find(&it->operands[0], ARM_T2, 256, 1), is_short ? SHORT : WORD, is_short);
    real_from_word(to, ARM_T1);
}

void convert_note_instruction(void)
{
    instructions++;
}

void convert_note_branch(void)
{
    branch_at = instructions;
}

bool convert_makes_unsigned(void)
{
    if (instructions != long_at + 3 || branch_at != long_at + 2) {
        return false;
    }
    real_from_long(real_register(0), &long_from, false);
    return true;
}

/* ---- To whole numbers ---- */

void convert_to_whole(const struct instruction *it)
{
    const uint32_t from = real_register(0);
    const struct operand *const to = &it->operands[0];

    if (it->opcode->field < IS_LONG) {
        real_to_word(ARM_T1, from);
        arm_store(ARM_T1, arm_find(to, ARM_T2, 4096, 1), WORD);
    } else {
        real_store_long(from, to, !is_unsigned);
    }
    real_pop();
}

/* ---- What isn't needed ---- */

void convert_note_byte(const struct instruction *it)
{
    if (it->operands[0].kind == OPERAND_NUMBER && it->operands[1].kind == OPERAND_MEMORY) {
        last_byte = it->operands[0].value.extra;
    }
}

/* fldcw and fnstcw. Something may read what the second one stores. */
void convert_note_control(const struct instruction *it)
{
    if (it->opcode->field == SET_CONTROL) {
        is_unsigned = last_byte == ROUND_DOWN;
        last_byte = 0;
    } else {
        arm_load_plain(ARM_T1, USUAL_CONTROL);
        arm_store(ARM_T1, arm_find(&it->operands[0], ARM_T2, 256, 1), SHORT);
    }
}

bool convert_leaves_out(const struct instruction *it)
{
    enum {
        SUBTRACT = 0xD8,
        SUBTRACT_FIELD = 4,
        XOR_FIELD = 6,
    };

    const bool is_subtraction = it->opcode->code == SUBTRACT && it->opcode->field == SUBTRACT_FIELD;
    const bool is_turning = it->opcode->encode == encode_arithmetic &&
                            it->opcode->field == XOR_FIELD && it->size == BYTE;

    return is_unsigned && (is_subtraction || is_turning);
}
