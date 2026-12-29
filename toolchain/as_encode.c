/* The bytes of an instruction, as in Intel's manual. If there is a shorter form for some registers
   or small numbers, that is used. */
#include "assembler.h"

enum {
    BYTE = 1,
    SHORT = 2,
    WORD = 4,
    ACCUMULATOR = 0, /* al, ax or eax */
    COUNT = 1,       /* cl */
    TWO_BYTES = 0x0F,
    SHORTER = 0x66, /* before one that works on 16 bits */
};

/* ---- Parts of them ---- */

static void check_count(const struct instruction *it, uint32_t least, uint32_t most)
{
    if (it->count < least || it->count > most) {
        stop("%s has %u operands here", it->opcode->name, (unsigned)it->count);
    }
}

/* Many have two codes: an even one for bytes, and the next for the rest. */
static void put_code(const struct instruction *it, uint32_t code)
{
    if (it->size == SHORT) {
        put_byte(SHORTER);
    }
    put_byte(it->size == BYTE ? code : code + 1);
}

static bool is_register(const struct operand *operand)
{
    return operand->kind == OPERAND_REGISTER;
}

static bool is_accumulator(const struct operand *operand)
{
    return is_register(operand) && operand->number == ACCUMULATOR;
}

/* Is it an address with no register? The accumulator has a shorter form for that. */
static bool is_plain_address(const struct operand *operand)
{
    return operand->kind == OPERAND_MEMORY && operand->number == NO_REGISTER &&
           operand->index == NO_REGISTER;
}

/* Does it fit in a byte that has a sign? */
static bool is_small(const struct instruction *it, const struct value *value)
{
    uint32_t number = value->extra;

    if (it->size == SHORT) {
        number = (uint32_t)(int16_t)number;
    }
    return value->symbol == NO_SYMBOL && number + 128 <= 255;
}

/* Writes a number after the rest of an instruction, as large as what it works on. */
static void put_amount(const struct instruction *it, const struct operand *operand)
{
    if (it->size == WORD) {
        put_value(operand->value, false);
        return;
    }
    if (operand->value.symbol != NO_SYMBOL) {
        stop("an address doesn't fit here");
    }
    put_number(operand->value.extra, it->size);
}

/* ---- Moving ---- */

static void move_number(const struct instruction *it)
{
    const struct operand *const to = &it->operands[1];

    if (is_register(to)) {
        if (it->size == SHORT) {
            put_byte(SHORTER);
        }
        put_byte((it->size == BYTE ? 0xB0U : 0xB8U) + to->number);
    } else {
        put_code(it, 0xC6);
        put_operand(0, to);
    }
    put_amount(it, &it->operands[0]);
}

void encode_move(const struct instruction *it)
{
    const struct operand *const from = &it->operands[0];
    const struct operand *const to = &it->operands[1];

    check_count(it, 2, 2);
    if (from->kind == OPERAND_NUMBER) {
        move_number(it);
    } else if (is_accumulator(to) && is_plain_address(from)) {
        put_code(it, 0xA0);
        put_value(from->value, false);
    } else if (is_accumulator(from) && is_plain_address(to)) {
        put_code(it, 0xA2);
        put_value(to->value, false);
    } else if (is_register(from)) {
        put_code(it, 0x88);
        put_operand(from->number, to);
    } else if (is_register(to)) {
        put_code(it, 0x8A);
        put_operand(to->number, from);
    } else {
        stop("one side of this must be a register");
    }
}

/* From 8 or 16 bits to more. The field is the size of the result. */
void encode_widen(const struct instruction *it)
{
    check_count(it, 2, 2);
    if (it->opcode->field == SHORT) {
        put_byte(SHORTER);
    }
    put_byte(TWO_BYTES);
    put_byte(it->opcode->code);
    put_operand(it->operands[1].number, &it->operands[0]);
}

void encode_address(const struct instruction *it)
{
    check_count(it, 2, 2);
    put_byte(it->opcode->code);
    put_operand(it->operands[1].number, &it->operands[0]);
}

void encode_push(const struct instruction *it)
{
    const struct operand *const what = &it->operands[0];

    check_count(it, 1, 1);
    if (it->size == SHORT) {
        put_byte(SHORTER);
    }
    if (is_register(what)) {
        put_byte(0x50U + what->number);
    } else if (what->kind != OPERAND_NUMBER) {
        put_byte(0xFF);
        put_operand(6, what);
    } else if (is_small(it, &what->value)) {
        put_byte(0x6A);
        put_byte(what->value.extra);
    } else {
        put_byte(0x68);
        put_amount(it, what);
    }
}

void encode_pop(const struct instruction *it)
{
    check_count(it, 1, 1);
    if (is_register(&it->operands[0])) {
        put_byte(0x58U + it->operands[0].number);
    } else {
        put_byte(0x8F);
        put_operand(0, &it->operands[0]);
    }
}

/* ---- Arithmetic ---- */

/* add, cmp and others like them. The field says which. */
void encode_arithmetic(const struct instruction *it)
{
    const struct operand *const from = &it->operands[0];
    const struct operand *const to = &it->operands[1];
    const uint32_t which = it->opcode->field;

    check_count(it, 2, 2);
    if (from->kind != OPERAND_NUMBER) {
        const bool is_from_register = is_register(from);

        if (!is_from_register && !is_register(to)) {
            stop("one side of this must be a register");
        }
        put_code(it, (which * 8) + (is_from_register ? 0 : 2));
        put_operand(is_from_register ? from->number : to->number, is_from_register ? to : from);
    } else if (it->size != BYTE && is_small(it, &from->value)) {
        put_code(it, 0x82);
        put_operand(which, to);
        put_byte(from->value.extra);
    } else {
        if (is_accumulator(to)) {
            put_code(it, (which * 8) + 4);
        } else {
            put_code(it, 0x80);
            put_operand(which, to);
        }
        put_amount(it, from);
    }
}

void encode_test(const struct instruction *it)
{
    const struct operand *const from = &it->operands[0];
    const struct operand *const to = &it->operands[1];

    check_count(it, 2, 2);
    if (from->kind != OPERAND_NUMBER) {
        const bool is_from_register = is_register(from);

        put_code(it, 0x84);
        put_operand(is_from_register ? from->number : to->number, is_from_register ? to : from);
        return;
    }
    if (is_accumulator(to)) {
        put_code(it, 0xA8);
    } else {
        put_code(it, 0xF6);
        put_operand(0, to);
    }
    put_amount(it, from);
}

/* Those with one operand: neg, div and so on. */
void encode_one(const struct instruction *it)
{
    check_count(it, 1, 1);
    put_code(it, it->opcode->code);
    put_operand(it->opcode->field, &it->operands[0]);
}

/* inc and dec */
void encode_step(const struct instruction *it)
{
    const struct operand *const what = &it->operands[0];

    check_count(it, 1, 1);
    if (is_register(what) && it->size != BYTE) {
        if (it->size == SHORT) {
            put_byte(SHORTER);
        }
        put_byte(it->opcode->code + what->number);
        return;
    }
    put_code(it, 0xFE);
    put_operand(it->opcode->field, what);
}

/* imul has one, two or three operands. */
void encode_multiply(const struct instruction *it)
{
    const struct operand *const last = &it->operands[it->count - 1];

    check_count(it, 1, 3);
    if (it->count == 1) {
        put_code(it, 0xF6);
        put_operand(5, last);
        return;
    }
    if (!is_register(last) || it->size == BYTE) {
        stop("the result of imul must be in a whole register");
    }
    if (it->size == SHORT) {
        put_byte(SHORTER);
    }
    if (it->operands[0].kind != OPERAND_NUMBER) {
        put_byte(TWO_BYTES);
        put_byte(0xAF);
        put_operand(last->number, &it->operands[0]);
        return;
    }
    const bool small = is_small(it, &it->operands[0].value);
    put_byte(small ? 0x6B : 0x69);
    put_operand(last->number, &it->operands[1]);
    if (small) {
        put_byte(it->operands[0].value.extra);
    } else {
        put_amount(it, &it->operands[0]);
    }
}

/* ---- Shifts ---- */

/* By a number, or by cl. With one operand it is by 1. */
void encode_shift(const struct instruction *it)
{
    const struct operand *const by = &it->operands[0];
    const uint32_t which = it->opcode->field;

    check_count(it, 1, 2);
    if (it->count == 1 || (by->kind == OPERAND_NUMBER && by->value.extra == 1)) {
        put_code(it, 0xD0);
        put_operand(which, &it->operands[it->count - 1]);
    } else if (by->kind == OPERAND_NUMBER) {
        put_code(it, 0xC0);
        put_operand(which, &it->operands[1]);
        put_byte(by->value.extra);
    } else {
        if (!is_register(by) || by->size != BYTE || by->number != COUNT) {
            stop("only cl can say how far to shift");
        }
        put_code(it, 0xD2);
        put_operand(which, &it->operands[1]);
    }
}

/* shld and shrd fill what is shifted from another register. With two operands it is by cl. */
void encode_double_shift(const struct instruction *it)
{
    const struct operand *const by = &it->operands[0];
    const bool by_number = by->kind == OPERAND_NUMBER;

    check_count(it, 2, 3);
    put_byte(TWO_BYTES);
    put_byte(by_number ? it->opcode->code : it->opcode->code + 1);
    put_operand(it->operands[it->count - 2].number, &it->operands[it->count - 1]);
    if (by_number) {
        put_byte(by->value.extra);
    }
}
