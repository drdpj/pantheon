/* What a source has that isn't an instruction: .long, .align and so on. */
#include "assembler.h"

#include <string.h>

/* ---- Sections ---- */

static void use_code(void)
{
    current_part = PART_CODE;
}

static void use_data(void)
{
    current_part = PART_DATA;
}

static void use_section(void)
{
    static const struct {
        const char *name;
        enum part part;
    } known[] = {
        {".text", PART_CODE},
        {".data", PART_DATA},
        {".rodata", PART_CONSTANTS},
    };

    for (uint32_t i = 0; i < sizeof known / sizeof known[0]; i++) {
        const size_t length = strlen(known[i].name);

        /* One such as .rodata.str1 is a part of the same. */
        if (strncmp(next, known[i].name, length) == 0 &&
            (next[length] == '.' || name_length(next) == length)) {
            current_part = known[i].part;
            next += strlen(next);
            return;
        }
    }
    stop("there is no place for the section %s", next);
}

/* ---- Numbers and text ---- */

static void put_numbers(uint32_t size)
{
    do {
        const struct value value = read_value();

        if (size == 4) {
            put_value(value, false);
        } else if (value.symbol == NO_SYMBOL) {
            put_number(value.extra, size);
        } else {
            stop("an address doesn't fit here");
        }
    } while (skip_over(','));
}

static void put_bytes(void)
{
    put_numbers(1);
}

static void put_shorts(void)
{
    put_numbers(2);
}

static void put_words(void)
{
    put_numbers(4);
}

static void put_space(void)
{
    for (uint32_t i = read_number(); i > 0; i--) {
        put_byte(0);
    }
}

static void align(void)
{
    put_alignment(read_number());
}

static void align_to_power(void)
{
    put_alignment(1U << (read_number() % 32));
}

/* A character after "\", as in C. "next" is at it. */
static uint32_t read_escape(void)
{
    static const char letters[] = "abfnrtv";
    static const char meanings[] = "\a\b\f\n\r\t\v";
    const char *const letter = *next != 0 ? strchr(letters, *next) : NULL;
    uint32_t value = 0;

    if (letter) {
        next++;
        return (uint32_t)meanings[letter - letters];
    }
    if (*next < '0' || *next > '7') {
        return (uint8_t)*next++;
    }
    for (uint32_t i = 0; i < 3 && *next >= '0' && *next <= '7'; i++) {
        value = (value * 8) + (uint32_t)(*next++ - '0');
    }
    return value;
}

static void put_text(void)
{
    do {
        expect('"');
        while (*next != '"') {
            if (*next == 0) {
                stop("this text has no end");
            }
            if (*next == '\\') {
                next++;
                put_byte(read_escape());
            } else {
                put_byte((uint8_t)*next++);
            }
        }
        next++;
    } while (skip_over(','));
}

static void put_text_and_zero(void)
{
    put_text();
    put_byte(0);
}

/* ---- Symbols ---- */

static struct label *read_label(void)
{
    skip_spaces();
    const uint32_t length = name_length(next);
    const int32_t number = label_find(next, length);

    if (length == 0) {
        stop("there should be a name before \"%s\"", next);
    }
    next += length;
    return &labels[number];
}

static void make_global(void)
{
    read_label()->is_global = true;
}

static void make_local(void)
{
    read_label()->is_local = true;
}

/* Reserves zeros for a symbol, which other files can have too, unless it is local. */
static void reserve(void)
{
    struct label *const label = read_label();

    expect(',');
    const uint32_t size = read_number();
    const uint32_t alignment = skip_over(',') ? read_number() : 4;
    if (label->part != PART_NONE) {
        stop("%s is here twice", label->name);
    }
    if (label->is_local) {
        struct bytes *const zeros = &parts[PART_ZERO].bytes; /* only "used" matters */

        zeros->used += (0 - zeros->used) % alignment;
        label->part = PART_ZERO;
        label->at = zeros->used;
        zeros->used += size;
    } else {
        label->part = PART_SHARED;
        label->is_global = true;
        label->at = size;
    }
}

/* What is only for a debugger, or for GNU's linker. */
static void ignore(void)
{
    next += strlen(next);
}

void assemble_directive(const char *name, uint32_t length)
{
    static const struct {
        const char *name;
        void (*act)(void);
    } directives[] = {
        {".text", use_code},
        {".data", use_data},
        {".section", use_section},
        {".byte", put_bytes},
        {".short", put_shorts},
        {".long", put_words},
        {".space", put_space},
        {".align", align},
        {".p2align", align_to_power},
        {".ascii", put_text},
        {".asciz", put_text_and_zero},
        {".globl", make_global},
        {".local", make_local},
        {".comm", reserve},
        {".size", ignore},
        {".type", ignore},
        {".ident", ignore},
        {".file", ignore},
    };

    skip_spaces();
    for (uint32_t i = 0; i < sizeof directives / sizeof directives[0]; i++) {
        if (strlen(directives[i].name) == length && memcmp(directives[i].name, name, length) == 0) {
            directives[i].act();
            return;
        }
    }
    stop("it doesn't know %.*s", (int)length, name);
}
