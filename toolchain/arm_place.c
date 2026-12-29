/* What x86 can do with one operand, for ARM: a register, a part of one, or a place in memory. */
#include "arm.h"

#include <string.h>

enum {
    HIGH = 4, /* ah has the number of al and this */
    HALF_REACH = 256,
    REACH = 4096,
    IS_AHEAD = 1U << 23, /* the offset is added, and not taken away */
};

static bool high_is_used;

/* ---- Registers ---- */

void arm_note_high_registers(const char *source)
{
    static const char *const names[] = {"%ah", "%bh", "%ch", "%dh"};

    for (uint32_t i = 0; i < sizeof names / sizeof names[0]; i++) {
        high_is_used = high_is_used || strstr(source, names[i]) != NULL;
    }
}

bool arm_is_high(const struct operand *operand)
{
    return operand->kind == OPERAND_REGISTER && operand->size == BYTE && operand->number >= HIGH;
}

static uint32_t register_of(uint32_t number)
{
    static const uint8_t registers[] = {ARM_A, ARM_C, ARM_D, 4, ARM_STACK, ARM_FRAME, 5, 6};

    return registers[number];
}

uint32_t arm_register(const struct operand *operand)
{
    if (operand->kind != OPERAND_REGISTER) {
        stop("this must be a register");
    }
    return register_of(arm_is_high(operand) ? operand->number - (uint32_t)HIGH : operand->number);
}

void arm_widen(uint32_t to, uint32_t from, uint32_t size, bool has_sign)
{
    const uint32_t code = size == BYTE ? 0xE6AF0070U : 0xE6BF0070U; /* sxtb and sxth */

    if (size == WORD) {
        arm_move(to, from);
    } else {
        arm_put(code | (has_sign ? 0 : 1U << 22) | to << 12 | from);
    }
}

/* ---- Memory ---- */

struct arm_place arm_find(const struct operand *operand, uint32_t spare, uint32_t reach,
                          uint32_t unit)
{
    struct arm_place place = {.base = spare, .offset = (int32_t)operand->value.extra};
    const bool has_base = operand->number != NO_REGISTER;

    if (operand->kind != OPERAND_MEMORY) {
        stop("this must be a place in memory");
    }
    if (operand->value.symbol != NO_SYMBOL || !has_base) {
        arm_load_number(spare, operand->value);
        place.offset = 0;
        if (has_base) {
            arm_operate(ARM_ADD, false, spare, spare, register_of(operand->number));
        }
    } else {
        place.base = register_of(operand->number);
    }
    if (operand->index != NO_REGISTER) {
        arm_operate_shifted(ARM_ADD, false, spare, place.base, register_of(operand->index), ARM_LSL,
                            operand->scale);
        place.base = spare;
    }
    const uint32_t size = place.offset < 0 ? 0 - (uint32_t)place.offset : (uint32_t)place.offset;
    if (size >= reach || size % unit != 0) {
        arm_add_number(spare, place.base, (uint32_t)place.offset);
        place = (struct arm_place){.base = spare};
    }
    return place;
}

/* The bits of an address, for a word or a byte. */
static uint32_t address_bits(struct arm_place place)
{
    const uint32_t base = place.base << 16;

    return place.offset < 0 ? base | (0 - (uint32_t)place.offset)
                            : base | IS_AHEAD | (uint32_t)place.offset;
}

/* The same for those that hold the offset in two parts. */
static uint32_t half_address_bits(struct arm_place place)
{
    const uint32_t bits = address_bits(place);

    return (bits & ~0xFFU) | (bits & 0xF0) << 4 | (bits & 0x0F);
}

void arm_load(uint32_t to, struct arm_place from, uint32_t size, bool has_sign)
{
    if (size == WORD) {
        arm_put(0xE5100000U | address_bits(from) | to << 12);
    } else if (size == BYTE && !has_sign) {
        arm_put(0xE5500000U | address_bits(from) | to << 12);
    } else {
        const uint32_t of_short = has_sign ? 0xF0 : 0xB0;
        const uint32_t kind = size == BYTE ? 0xD0 : of_short;

        arm_put(0xE1500000U | half_address_bits(from) | to << 12 | kind);
    }
}

void arm_store(uint32_t from, struct arm_place to, uint32_t size)
{
    if (size == SHORT) {
        arm_put(0xE14000B0U | half_address_bits(to) | from << 12);
    } else {
        arm_put((size == WORD ? 0xE5000000U : 0xE5400000U) | address_bits(to) | from << 12);
    }
}

/* ---- Either ---- */

uint32_t arm_read(const struct operand *operand, uint32_t size, uint32_t to)
{
    if (operand->kind == OPERAND_NUMBER) {
        arm_load_number(to, operand->value);
        return to;
    }
    if (operand->kind == OPERAND_MEMORY) {
        arm_load(to, arm_find(operand, to, size == SHORT ? HALF_REACH : REACH, 1), size, false);
        return to;
    }
    const uint32_t from = arm_register(operand);
    if (arm_is_high(operand)) {
        arm_operate_shifted(ARM_MOV, false, to, 0, from, ARM_LSR, 8);
        return to;
    }
    return from;
}

/* Changes one byte of a register that may have something in the others. */
static void write_byte(const struct operand *operand, uint32_t from, uint32_t spare)
{
    const uint32_t to = arm_register(operand);
    const uint32_t shift = arm_is_high(operand) ? 8 : 0;

    arm_widen(spare, from, BYTE, false);
    arm_operate_number(ARM_BIC, false, to, to, 0xFFU << shift, spare);
    arm_operate_shifted(ARM_ORR, false, to, to, spare, ARM_LSL, shift);
}

void arm_write(const struct operand *operand, uint32_t size, uint32_t from, uint32_t spare)
{
    if (operand->kind == OPERAND_MEMORY) {
        arm_store(from, arm_find(operand, spare, size == SHORT ? HALF_REACH : REACH, 1), size);
    } else if (size == BYTE && high_is_used) {
        write_byte(operand, from, spare);
    } else {
        arm_move(arm_register(operand), from);
    }
}
