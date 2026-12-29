/* What x86 can do with one operand, for ARM: a register, a part of one, or a place in memory. */
#include "arm.h"

#include <string.h>

enum {
    HIGH = 4, /* ah has the number of al and this */
    HALF_REACH = 256,
    REACH = 4096,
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
    static const uint8_t registers[] = {
        ARM_A, ARM_C, ARM_D, ARM_B, ARM_STACK, ARM_FRAME, ARM_SOURCE, ARM_TARGET,
    };

    return registers[number];
}

uint32_t arm_register(const struct operand *operand)
{
    if (operand->kind != OPERAND_REGISTER) {
        stop("this must be a register");
    }
    return register_of(arm_is_high(operand) ? operand->number - (uint32_t)HIGH : operand->number);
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
    if (place.base == ARM_STACK && operand->index != NO_REGISTER) {
        arm_move(spare, ARM_STACK);
        place.base = spare;
    }
    if (operand->index != NO_REGISTER) {
        arm_operate_shifted(ARM_ADD, false, spare, place.base, register_of(operand->index), ARM_LSL,
                            operand->scale);
        place.base = spare;
    }
    if (!arm_offset_fits(place.offset, reach, unit)) {
        arm_add_number(spare, place.base, (uint32_t)place.offset);
        place = (struct arm_place){.base = spare};
    }
    return place;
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
    if (from == ARM_STACK) { /* not every instruction can have it */
        arm_move(to, from);
        return to;
    }
    return from;
}

void arm_write(const struct operand *operand, uint32_t size, uint32_t from, uint32_t spare)
{
    if (operand->kind == OPERAND_MEMORY) {
        arm_store(from, arm_find(operand, spare, size == SHORT ? HALF_REACH : REACH, 1), size);
    } else if (size == BYTE && high_is_used) {
        arm_insert_byte(arm_register(operand), from, arm_is_high(operand) ? 8 : 0, spare);
    } else {
        arm_move(arm_register(operand), from);
    }
}
