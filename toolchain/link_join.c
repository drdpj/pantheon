/* Joins objects to a program. */
#include "linker.h"

#include <stdio.h>
#include <stdlib.h>
#include <string.h>

enum {
    HASH_SIZE = 4096,
    CODE_ALIGNMENT = 16,
    DATA_ALIGNMENT = 32, /* the most that pcc asks for */
};

/* What is known about each symbol of the program, beside what the output has. */
struct known {
    uint32_t next; /* with the same hash, and 1 more */
    bool is_used;
    const char *file; /* that has it */
};

static struct output output;
static struct known *known;
static uint32_t known_room;
static uint32_t first[HASH_SIZE]; /* the number of a symbol, and 1 more */

static const char *name_of(uint32_t number)
{
    return (const char *)output.names.at + output.symbols[number].name;
}

/* ---- Symbols ---- */

static uint32_t hash_of(const char *name)
{
    uint32_t hash = 0;

    for (; *name; name++) {
        hash = (hash * 31) + (uint8_t)*name;
    }
    return hash % HASH_SIZE;
}

/* Returns the number of the symbol with a name, and 1 more, or 0. */
static uint32_t find(const char *name)
{
    for (uint32_t i = first[hash_of(name)]; i != 0; i = known[i - 1].next) {
        if (strcmp(name_of(i - 1), name) == 0) {
            return i;
        }
    }
    return 0;
}

static uint32_t add(const char *name, uint32_t section, uint32_t value)
{
    const uint32_t number = output_add_symbol(&output, name, section, value);

    known = make_room(known, number, &known_room, sizeof *known);
    if (name) {
        known[number].next = first[hash_of(name)];
        first[hash_of(name)] = number + 1;
    }
    return number;
}

/* Nothing uses "main", but it may be in a library, as pcc's is. */
void join_start(void)
{
    output_start(&output, 0); /* the first object says for which processor */
    const uint32_t number = add("main", SECTION_NONE, 0);

    known[number].is_used = true;
}

bool join_wants(const char *name)
{
    const uint32_t found = find(name);

    return found != 0 && known[found - 1].is_used &&
           output.symbols[found - 1].section == SECTION_NONE;
}

/* Adds a symbol that has a name, or what this file says about one that is there. */
static uint32_t add_named(const struct object *object, struct symbol symbol)
{
    const char *const name = object->names + symbol.name;
    const uint32_t found = find(name);
    const uint32_t number = found != 0 ? found - 1 : add(name, SECTION_NONE, 0);
    struct symbol *const there = &output.symbols[number];

    if (symbol.section == SECTION_NONE) {
        return number;
    }
    if (symbol.section == SECTION_SHARED && there->section != SECTION_NONE) {
        /* One that has a value counts more, and of two that don't, the larger one. */
        if (there->section == SECTION_SHARED && there->value < symbol.value) {
            there->value = symbol.value;
        }
        return number;
    }
    if (there->section != SECTION_NONE && there->section != SECTION_SHARED) {
        stop("%s is in both %s and %s", name, known[number].file, object->file);
    }
    there->section = symbol.section;
    there->value = symbol.value;
    known[number].file = object->file;
    return number;
}

/* ---- Objects ---- */

void join_object(const struct object *object)
{
    const struct object_header *const header = &object->header;
    uint32_t starts[SECTION_COUNT] = {0};
    uint32_t *const numbers = calloc((size_t)header->symbol_count + 1, sizeof *numbers);

    if (!numbers) {
        stop("there isn't enough memory");
    }
    output.machine = header->machine;
    bytes_align(&output.code, CODE_ALIGNMENT);
    bytes_align(&output.data, DATA_ALIGNMENT);
    starts[SECTION_CODE] = output.code.used;
    starts[SECTION_DATA] = output.data.used;
    starts[SECTION_ZERO] = output_reserve(&output, header->zero_size, DATA_ALIGNMENT);
    bytes_add(&output.code, object->code, header->code_size);
    bytes_add(&output.data, object->data, header->data_size);
    for (uint32_t i = 0; i < header->symbol_count; i++) {
        struct symbol symbol = object_get_symbol(object, i);

        symbol.value += starts[symbol.section];
        numbers[i] =
            symbol.name != 0 ? add_named(object, symbol) : add(NULL, symbol.section, symbol.value);
    }
    for (uint32_t i = 0; i < header->change_count; i++) {
        struct change change = object_get_change(object, i);

        change.offset += starts[change.section];
        change.symbol = numbers[change.symbol];
        known[change.symbol].is_used = true;
        output_add_change(&output, change);
    }
    free(numbers);
}

/* ---- The end ---- */

struct bytes join_finish(bool is_shown)
{
    const uint32_t main_number = find("main");

    if (main_number == 0 || output.symbols[main_number - 1].section != SECTION_CODE) {
        stop("no file has main");
    }
    for (uint32_t i = 0; i < output.symbol_count; i++) {
        struct symbol *const symbol = &output.symbols[i];

        if (symbol->section == SECTION_SHARED) {
            symbol->section = SECTION_ZERO;
            symbol->value = output_reserve(&output, symbol->value, CODE_ALIGNMENT);
        } else if (symbol->section == SECTION_NONE && known[i].is_used && is_shown) {
            printf("%s\n", name_of(i));
        }
    }
    return output_file(&output);
}
