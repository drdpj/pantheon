/* The bytes that say where an operand is, as in Intel's manual. */
#include "x86.h"

enum {
    HAS_INDEX = 4, /* in place of a register: another byte follows */
    NO_INDEX = 4,
    NO_BASE = 5,
    SMALL_DISTANCE = 0x40,
    LARGE_DISTANCE = 0x80,
    ONLY_REGISTER = 0xC0,
};

static uint32_t distance_kind(const struct operand *operand)
{
    const uint32_t extra = operand->value.extra;

    if (operand->number == NO_REGISTER) {
        return 0; /* it always has a whole word */
    }
    if (operand->value.symbol != NO_SYMBOL || extra + 128 > 255) {
        return LARGE_DISTANCE;
    }
    /* Nothing for the distance would have another meaning with %ebp. */
    return extra != 0 || operand->number == FRAME_POINTER ? SMALL_DISTANCE : 0;
}

void put_operand(uint32_t field, const struct operand *operand)
{
    const uint32_t kind = distance_kind(operand);
    const uint32_t base = operand->number == NO_REGISTER ? NO_BASE : operand->number;

    field *= 8;
    if (operand->kind == OPERAND_REGISTER) {
        put_byte(ONLY_REGISTER + field + operand->number);
        return;
    }
    if (operand->kind != OPERAND_MEMORY) {
        stop("this must be a register or a place in memory");
    }
    if (operand->index != NO_REGISTER) {
        put_byte(kind + field + HAS_INDEX);
        put_byte((operand->scale * 0x40U) + (operand->index * 8U) + base);
    } else {
        put_byte(kind + field + base);
        if (operand->number == STACK_POINTER) {
            put_byte((NO_INDEX * 8) + STACK_POINTER);
        }
    }
    if (kind == SMALL_DISTANCE) {
        put_byte(operand->value.extra);
    } else if (kind == LARGE_DISTANCE || operand->number == NO_REGISTER) {
        put_value(operand->value);
    }
}
