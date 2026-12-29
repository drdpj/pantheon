/* Moving, the stack, calls and returns. */
#include "arm.h"

enum {
    CALL = 0xE8,
    JUMP_REGISTER = 0xE12FFF10U,
    CALL_REGISTER = 0xE12FFF30U,
    PUSH = 0xE52D0004U,
    POP = 0xE49D0004U,
    PUSH_FRAME = 0xE92D4800U, /* r11 and lr */
    POP_FRAME = 0xE8BD4800U,
    LEAVE = 0xC9,
    SIGN = 0x99, /* cltd */
    REPEAT = 0xF3,
    FAR_ENOUGH = 1500, /* where some numbers may go after a jump */
};

static bool repeats;       /* there was a "rep" before this instruction */
static uint32_t procedure; /* where the last one begins */

/* ---- Moving ---- */

void encode_move(const struct instruction *it)
{
    const struct operand *const from = &it->operands[0];
    const struct operand *const to = &it->operands[1];
    const bool is_whole = to->kind == OPERAND_REGISTER && it->size == WORD;

    if (it->count != 2) {
        stop("mov has two operands");
    }
    if (it->size == BYTE) {
        convert_note_byte(it);
    }
    if (is_whole) {
        arm_move(arm_register(to), arm_read(from, WORD, arm_register(to)));
    } else {
        arm_write(to, it->size, arm_read(from, it->size, ARM_T1), ARM_T2);
    }
}

/* From 8 or 16 bits to more. The field is the size of the result, and the code says what from. */
void encode_widen(const struct instruction *it)
{
    const struct operand *const from = &it->operands[0];
    const uint32_t to = arm_register(&it->operands[1]);
    const uint32_t size = (it->opcode->code & 1) != 0 ? SHORT : BYTE;
    const bool has_sign = it->opcode->code >= 0xBE;

    if (from->kind == OPERAND_MEMORY) {
        arm_load(to, arm_find(from, ARM_T2, 256, 1), size, has_sign);
    } else {
        struct operand part = *from;

        part.size = (uint8_t)size;
        arm_widen(to, arm_read(&part, size, ARM_T1), size, has_sign);
    }
}

void encode_address(const struct instruction *it)
{
    const struct arm_place place = arm_find(&it->operands[0], ARM_T2, UINT32_MAX, 1);

    arm_add_number(arm_register(&it->operands[1]), place.base, (uint32_t)place.offset);
}

/* ---- The stack ---- */

/* On ARM the end of the stack must always be at a whole word. */
static uint32_t whole_words(uint32_t size)
{
    return (size + WORD - 1) & ~(uint32_t)(WORD - 1);
}

/* add and sub, for the stack pointer. */
void encode_stack_change(const struct instruction *it, enum arm_operation operation)
{
    const struct operand *const by = &it->operands[0];

    if (by->kind == OPERAND_NUMBER) {
        const uint32_t size = whole_words(by->value.extra);

        arm_add_number(ARM_STACK, ARM_STACK, operation == ARM_ADD ? size : 0 - size);
    } else {
        arm_operate(operation, false, ARM_STACK, ARM_STACK, arm_read(by, WORD, ARM_T2));
        arm_operate_number(ARM_BIC, false, ARM_STACK, ARM_STACK, WORD - 1, ARM_T2);
    }
    arm_flags = FLAGS_NONE;
}

void arm_note_procedure(void)
{
    procedure = parts[PART_CODE].bytes.used;
}

/* At the start of a procedure the frame's register goes there with the return address, so that the
   arguments are where they are on x86. Anywhere else it is an argument itself. */
void encode_push(const struct instruction *it)
{
    const bool is_start = procedure == parts[PART_CODE].bytes.used;
    const uint32_t from = arm_read(&it->operands[0], WORD, ARM_T1);

    arm_put(from == ARM_FRAME && is_start ? PUSH_FRAME : PUSH | from << 12);
}

void encode_pop(const struct instruction *it)
{
    const struct operand *const to = &it->operands[0];

    if (to->kind == OPERAND_REGISTER) {
        const uint32_t number = arm_register(to);

        arm_put(number == ARM_FRAME ? POP_FRAME : POP | number << 12);
    } else {
        arm_put(POP | ARM_T1 << 12);
        arm_write(to, WORD, ARM_T1, ARM_T2);
    }
}

void encode_enter(const struct instruction *it)
{
    arm_put(PUSH_FRAME);
    arm_move(ARM_FRAME, ARM_STACK);
    arm_add_number(ARM_STACK, ARM_STACK, 0 - whole_words(it->operands[0].value.extra));
}

/* ---- Calls ---- */

void encode_jump(const struct instruction *it)
{
    const struct operand *const to = &it->operands[0];
    const bool is_call = it->opcode->code == CALL;

    if (to->is_indirect) {
        const uint32_t place = arm_read(to, WORD, ARM_T2);

        arm_put((is_call ? CALL_REGISTER : JUMP_REGISTER) | place);
    } else if (is_call) {
        put_distance(0xEB000000U, to->value);
    } else {
        arm_jump(ARM_ALWAYS, to->value);
        real_note_jump(to->value);
    }
    arm_flags = FLAGS_NONE;
    if (is_call) {
        real_note_call();
    } else {
        real_note_end();
        arm_put_numbers(false, FAR_ENOUGH);
    }
}

void encode_return(const struct instruction *it)
{
    if (it->count != 0) {
        arm_add_number(ARM_STACK, ARM_STACK, it->operands[0].value.extra);
    }
    arm_put(JUMP_REGISTER | ARM_T3);
    real_note_end();
    arm_put_numbers(false, 0);
}

/* ---- Those without operands ---- */

/* Copies ecx words, shorts or bytes from esi to edi, or one. */
static void copy(uint32_t size)
{
    static const uint32_t loads[] = {
        [BYTE] = 0x14D53001,
        [SHORT] = 0x10D530B2,
        [WORD] = 0x14953004,
    };
    static const uint32_t stores[] = {
        [BYTE] = 0x14C63001,
        [SHORT] = 0x10C630B2,
        [WORD] = 0x14863004,
    };

    enum {
        NOT_THE_CONDITION = 0x0FFFFFFF,
    };

    if (repeats) {
        arm_operate_number(ARM_CMP, true, 0, ARM_C, 0, ARM_T1);
        arm_put(loads[size]);
        arm_put(stores[size]);
        arm_put(0x12511001); /* subsne r1, r1, #1 */
        arm_put(0x1AFFFFFB); /* bne, to the load */
        arm_flags = FLAGS_NONE;
    } else {
        arm_put(0xE0000000U | (loads[size] & NOT_THE_CONDITION));
        arm_put(0xE0000000U | (stores[size] & NOT_THE_CONDITION));
    }
    repeats = false;
}

void encode_plain(const struct instruction *it)
{
    switch (it->opcode->code) {
    case REPEAT:
        repeats = true;
        break;
    case LEAVE:
        arm_move(ARM_STACK, ARM_FRAME);
        arm_put(POP_FRAME);
        break;
    case SIGN:
        arm_operate_shifted(ARM_MOV, false, ARM_D, 0, ARM_A, ARM_ASR, 31);
        break;
    case 0xA4:
        copy(BYTE);
        break;
    case 0x66A5:
        copy(SHORT);
        break;
    case 0xA5:
        copy(WORD);
        break;
    case 0xD9E0:
        encode_float_register(it);
        break;
    default:
        stop("there is no %s for ARM here", it->opcode->name);
    }
}
