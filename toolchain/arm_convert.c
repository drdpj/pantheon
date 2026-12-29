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
    TOP = 0x41F00000, /* the higher half of 2 to the power of 32, as a double */
};

static uint32_t last_byte; /* that was written to memory */
static bool is_unsigned;

/* How many instructions there have been, and at which of them a long number was last read. */
static uint32_t instructions;
static uint32_t long_at = UINT32_MAX / 2; /* none yet */
static uint32_t branch_at;
static struct operand long_from;

/* ---- Moving between the two kinds of register ---- */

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

/* ---- To real numbers ---- */

static void convert_long(uint32_t to, const struct operand *from, bool has_sign)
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

void convert_to_real(const struct instruction *it)
{
    const uint32_t to = real_push();
    const bool is_short = it->opcode->code == HALF_WORD;

    if (it->opcode->field >= IS_LONG) {
        convert_long(to, &it->operands[0], true);
        long_from = it->operands[0];
        long_at = instructions;
        return;
    }
    arm_load(ARM_T1, arm_find(&it->operands[0], ARM_T2, 256, 1), is_short ? SHORT : WORD, is_short);
    put_word(to, ARM_T1);
    convert_word(to, true);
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
    convert_long(real_register(0), &long_from, false);
    return true;
}

/* ---- To whole numbers ---- */

void convert_to_whole(const struct instruction *it)
{
    const uint32_t from = real_register(0);
    const struct operand *const to = &it->operands[0];

    if (it->opcode->field < IS_LONG) {
        arm_put(0xEEBD0BC0U | REAL_T1 << 12 | from); /* vcvt.s32.f64 */
        get_word(ARM_T1, REAL_T1);
        arm_store(ARM_T1, arm_find(to, ARM_T2, 4096, 1), WORD);
    } else {
        arm_put(0xEEB00B40U | REAL_T1 << 12 | from); /* vmov.f64 */
        arm_call_help(is_unsigned ? HELP_TO_UNSIGNED : HELP_TO_SIGNED);
        struct arm_place place = arm_find(to, ARM_T3, 4092, 1);

        arm_store(ARM_T1, place, WORD);
        place.offset += WORD;
        arm_store(ARM_T2, place, WORD);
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
