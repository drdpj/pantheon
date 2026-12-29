/* What an instruction works on: %eax, $4, 8(%ebp) and so on. */
#include "assembler.h"

#include <ctype.h>
#include <string.h>

enum {
    REGISTERS = 8,
};

static const char registers[][REGISTERS][4] = {
    {"al", "cl", "dl", "bl", "ah", "ch", "dh", "bh"},
    {"ax", "cx", "dx", "bx", "sp", "bp", "si", "di"},
    {"eax", "ecx", "edx", "ebx", "esp", "ebp", "esi", "edi"},
};

/* ---- Reading ---- */

/* %st is the first of the x87's, and %st(1) the second. */
static void read_float_register(struct operand *operand)
{
    operand->kind = OPERAND_FLOAT;
    if (skip_over('(')) {
        operand->number = (uint8_t)(read_number() % REGISTERS);
        expect(')');
    }
}

static struct operand read_register(void)
{
    struct operand operand = {.kind = OPERAND_REGISTER, .size = 1};
    const uint32_t length = name_length(next);
    const char *const name = next;

    next += length;
    if (length == 2 && memcmp(name, "st", 2) == 0) {
        read_float_register(&operand);
        return operand;
    }
    for (uint32_t i = 0; i < sizeof registers / sizeof registers[0]; i++) {
        for (uint32_t j = 0; j < REGISTERS; j++) {
            if (strlen(registers[i][j]) == length && memcmp(name, registers[i][j], length) == 0) {
                operand.number = (uint8_t)j;
                return operand;
            }
        }
        operand.size *= 2;
    }
    stop("there is no register %%%s", name);
}

static uint8_t read_address_register(void)
{
    expect('%');
    const struct operand operand = read_register();
    if (operand.kind != OPERAND_REGISTER || operand.size != 4) {
        stop("an address must be in a whole register");
    }
    return operand.number;
}

static uint8_t read_scale(void)
{
    const uint32_t scale = read_number();

    for (uint8_t i = 0; i < 4; i++) {
        if (scale == 1U << i) {
            return i;
        }
    }
    stop("it can't multiply by %u here", (unsigned)scale);
}

/* The registers of an address, such as (%eax,%ecx,4), after the "(". */
static void read_registers(struct operand *operand)
{
    if (!skip_over(',')) {
        operand->number = read_address_register();
        if (skip_over(')')) {
            return;
        }
        expect(',');
    }
    operand->index = read_address_register();
    if (operand->index == STACK_POINTER) {
        stop("%%esp can't be multiplied");
    }
    if (skip_over(',')) {
        operand->scale = read_scale();
    }
    expect(')');
}

struct operand read_operand(void)
{
    struct operand operand = {
        .number = NO_REGISTER,
        .index = NO_REGISTER,
        .value = {.symbol = NO_SYMBOL},
    };
    const bool is_indirect = skip_over('*');

    if (skip_over('%')) {
        operand = read_register();
    } else if (skip_over('$')) {
        operand.kind = OPERAND_NUMBER;
        operand.value = read_value();
    } else {
        operand.kind = OPERAND_MEMORY;
        skip_spaces();
        if (*next != '(') {
            operand.value = read_value();
        }
        if (skip_over('(')) {
            read_registers(&operand);
        }
    }
    operand.is_indirect = is_indirect;
    return operand;
}
