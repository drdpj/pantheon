/* The bytes of jumps, of those with nothing special, and of those for the x87. */
#include "assembler.h"

enum {
    CALL = 0xE8,
    INDIRECT = 0xFF,
    HAS_NUMBER = 0xC2, /* a return that takes something off the stack */
};

/* ---- Jumps ---- */

/* call and jmp. The field is for those through a register or a place in memory. */
void encode_jump(const struct instruction *it)
{
    const struct operand *const to = &it->operands[0];

    if (it->count != 1 || (!to->is_indirect && to->kind != OPERAND_MEMORY)) {
        stop("%s must have one place to go to", it->opcode->name);
    }
    if (to->is_indirect) {
        put_byte(INDIRECT);
        put_operand(it->opcode->field, to);
    } else if (it->opcode->code == CALL) {
        put_byte(CALL);
        put_value(to->value, true);
    } else {
        put_jump(it->opcode->code, to->value);
    }
}

void encode_branch(const struct instruction *it)
{
    if (it->count != 1 || it->operands[0].kind != OPERAND_MEMORY) {
        stop("%s must have one place to go to", it->opcode->name);
    }
    put_jump(it->opcode->code, it->operands[0].value);
}

/* ---- Those with nothing special ---- */

/* The code has one or two bytes, and the higher is first. */
static void put_both(uint32_t code)
{
    if (code > 0xFF) {
        put_byte(code >> 8);
    }
    put_byte(code);
}

void encode_plain(const struct instruction *it)
{
    if (it->count != 0) {
        stop("%s has no operands", it->opcode->name);
    }
    put_both(it->opcode->code);
}

void encode_return(const struct instruction *it)
{
    if (it->count == 0) {
        put_byte(it->opcode->code);
    } else {
        put_byte(HAS_NUMBER);
        put_number(it->operands[0].value.extra, 2);
    }
}

void encode_enter(const struct instruction *it)
{
    if (it->count != 2 || it->operands[0].value.extra > 0xFFFF) {
        stop("enter must have two numbers, and the first can be 65535 at most");
    }
    put_byte(it->opcode->code);
    put_number(it->operands[0].value.extra, 2);
    put_byte(it->operands[1].value.extra);
}

/* ---- The x87 ---- */

void encode_float_memory(const struct instruction *it)
{
    if (it->count != 1 || it->operands[0].kind != OPERAND_MEMORY) {
        stop("%s must have one place in memory", it->opcode->name);
    }
    put_byte(it->opcode->code);
    put_operand(it->opcode->field, &it->operands[0]);
}

static void put_float_register(const struct instruction *it, const struct operand *operand)
{
    uint32_t number = it->opcode->field; /* if it doesn't say */

    if (operand) {
        if (operand->kind != OPERAND_FLOAT) {
            stop("%s must have a register of the x87", it->opcode->name);
        }
        number = operand->number;
    }
    put_both(it->opcode->code + number);
}

void encode_float_register(const struct instruction *it)
{
    put_float_register(it, it->count != 0 ? &it->operands[0] : NULL);
}

/* One of the pair is always the first register. */
void encode_float_pair(const struct instruction *it)
{
    const struct operand *other = NULL;

    if (it->count != 0) {
        other = &it->operands[it->count - 1];
    }
    if (it->count == 2 && other->number == 0) {
        other = &it->operands[0];
    }
    put_float_register(it, other);
}

/* Only %ax can have the x87's status here. */
void encode_float_status(const struct instruction *it)
{
    if (it->count != 1 || it->operands[0].kind != OPERAND_REGISTER || it->operands[0].size != 2 ||
        it->operands[0].number != 0) {
        stop("%s must have %%ax", it->opcode->name);
    }
    put_both(it->opcode->code);
}
