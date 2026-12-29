/* Names, numbers and expressions. */
#include "assembler.h"

#include <ctype.h>
#include <stdlib.h>

const char *next;

void skip_spaces(void)
{
    while (*next == ' ' || *next == '\t' || *next == '\r') {
        next++;
    }
}

bool skip_over(char character)
{
    skip_spaces();
    if (*next != character) {
        return false;
    }
    next++;
    return true;
}

void expect(char character)
{
    if (!skip_over(character)) {
        stop("there should be a %c before \"%s\"", character, next);
    }
}

bool is_name_start(char character)
{
    return isalpha((unsigned char)character) || character == '_' || character == '.';
}

uint32_t name_length(const char *from)
{
    uint32_t length = 0;

    while (is_name_start(from[length]) || isdigit((unsigned char)from[length]) ||
           from[length] == '$') {
        length++;
    }
    return length;
}

/* A number as in C, or a symbol. */
static struct value read_term(void)
{
    struct value value = {.symbol = NO_SYMBOL};
    char *end = NULL;

    skip_spaces();
    if (is_name_start(*next)) {
        const uint32_t length = name_length(next);

        value.symbol = label_find(next, length);
        labels[value.symbol].is_used = true;
        next += length;
        return value;
    }
    if (!isdigit((unsigned char)*next)) {
        stop("there should be a number or a name before \"%s\"", next);
    }
    if ((next[1] == 'f' || next[1] == 'b') && !isalnum((unsigned char)next[2])) {
        value.symbol = label_numbered((uint32_t)(next[0] - '0'), next[1] == 'f');
        next += 2;
        return value;
    }
    value.extra = (uint32_t)strtoul(next, &end, 0);
    next = end;
    return value;
}

/* Terms with "+" or "-" between them. Only one can be a symbol, and it can't be taken away. */
struct value read_value(void)
{
    struct value all = {.symbol = NO_SYMBOL};
    bool is_less = false;

    for (;;) {
        if (skip_over('-')) {
            is_less = !is_less; /* pcc writes 4+-12 */
        }
        const struct value term = read_term();

        if (term.symbol != NO_SYMBOL && (is_less || all.symbol != NO_SYMBOL)) {
            stop("it can't work out this address");
        }
        if (term.symbol != NO_SYMBOL) {
            all.symbol = term.symbol;
        }
        all.extra += is_less ? 0 - term.extra : term.extra;
        is_less = skip_over('-');
        if (!is_less && !skip_over('+')) {
            return all;
        }
    }
}

uint32_t read_number(void)
{
    const struct value value = read_value();

    if (value.symbol != NO_SYMBOL) {
        stop("this must be a number");
    }
    return value.extra;
}
