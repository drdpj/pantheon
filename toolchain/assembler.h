/* What the parts of the assembler share. toolchain.h says what is in each. */
#ifndef ASSEMBLER_H
#define ASSEMBLER_H

#include "toolchain.h"

enum {
    NO_SYMBOL = -1
};

/* A number, or a symbol and how far from it. */
struct value {
    int32_t symbol; /* or NO_SYMBOL */
    uint32_t extra;
};

/* ---- as_symbol.c ---- */

/* Where the parts of a source go. An object has the last two in one. */
enum part {
    PART_NONE, /* not defined, or not here */
    PART_CODE,
    PART_DATA,
    PART_CONSTANTS,
    PART_ZERO,
    PART_SHARED, /* zeros that other files may have too. "at" is how many */
    PART_COUNT,
};

struct label {
    char *name; /* null if it is one such as "1:" */
    enum part part;
    uint32_t at;     /* in the part, without its pieces */
    uint32_t pieces; /* how many of those are before it */
    bool is_global;
    bool is_local; /* it was in a .local */
    bool is_used;
    int32_t next; /* with the same hash */
};

extern struct label *labels;
extern uint32_t label_count;

int32_t label_find(const char *name, uint32_t length);
/* For "1f" and "1b". */
int32_t label_numbered(uint32_t digit, bool is_after);
void label_define(int32_t number);
void label_define_numbered(uint32_t digit);

/* ---- as_section.c ---- */

/* Something whose length isn't known until the end. It isn't in the bytes of its section. */
struct piece {
    uint32_t at;        /* in the bytes: it goes before the one here */
    uint32_t alignment; /* 0 if it is a jump */
    uint32_t opcode;    /* of the short jump */
    struct value to;
    bool is_long;
};

enum place_kind {
    PLACE_WORD,     /* it has an address */
    PLACE_DISTANCE, /* or how far it is to there. The target says how */
    PLACE_SPLIT,    /* an address in two instructions, for AArch64 */
};

struct address_place {
    enum place_kind kind;
    uint32_t at;
    uint32_t pieces;
    struct value to;
};

struct part_contents {
    struct bytes bytes;
    struct piece *pieces;
    uint32_t piece_count;
    uint32_t piece_room;
    struct address_place *places;
    uint32_t place_count;
    uint32_t place_room;
    uint32_t *sizes; /* of all the pieces before each one. There is one more for the end */
    uint32_t alignment;
};

extern struct part_contents parts[PART_COUNT];
extern enum part current_part;

void put_byte(uint32_t byte);
void put_number(uint32_t number, uint32_t size); /* the lowest byte is first */
void put_value(struct value value);
/* For a call or a jump whose length doesn't change. "word" is what the target wants there. */
void put_distance(uint32_t word, struct value to);
/* Two instructions that have an address, and have what is added to the symbol already. */
void put_split(uint32_t low, uint32_t high, struct value value);
void put_alignment(uint32_t alignment);
void put_jump(uint32_t opcode, struct value to);
/* Decides which jumps are long, once the whole source is there. */
void sections_finish(void);
/* Where something is in its section, after that. */
uint32_t final_place(enum part part, uint32_t at, uint32_t pieces);
bool jump_is_inside(const struct value *to, enum part part);

/* ---- as_read.c ---- */

extern const char *next; /* what is left of the line */

void skip_spaces(void);
/* Goes past a character, if it is next. */
bool skip_over(char character);
void expect(char character);
bool is_name_start(char character);
/* Finds the end of a name. */
uint32_t name_length(const char *from);
struct value read_value(void);
uint32_t read_number(void);

/* ---- as_operand.c ---- */

enum {
    NO_REGISTER = 0xFF,
    STACK_POINTER = 4,
    FRAME_POINTER = 5
};

enum operand_kind {
    OPERAND_REGISTER,
    OPERAND_FLOAT, /* a register of the x87 */
    OPERAND_NUMBER,
    OPERAND_MEMORY,
};

struct operand {
    enum operand_kind kind;
    bool is_indirect; /* it begins with "*" */
    uint8_t number;   /* of the register, or the one that has an address */
    uint8_t index;    /* another register, that is multiplied by the scale and added */
    uint8_t scale;    /* the power of 2 */
    uint8_t size;     /* of a register, in bytes */
    struct value value;
};

struct operand read_operand(void);
/* ---- x86_target.c or arm_target.c ---- */

extern const char target_name[]; /* of the program */
extern const uint32_t target_machine;
extern const enum change_kind target_call; /* how the loader changes a call */

void target_start(const char *source); /* the whole text */
void target_finish(void);
/* The word for a jump at "from" in the code, which has "word" until then. */
uint32_t target_distance(uint32_t word, uint32_t from, uint32_t to);
/* Changes the address in a pair of instructions. */
void target_put_split(uint8_t *at, uint32_t number);
/* Something will be aligned in the code. */
void target_before_gap(void);
void target_fill_gap(struct bytes *bytes, uint32_t size);
struct instruction;
void target_before_instruction(const struct instruction *it);
void target_note_label(int32_t label);

/* ---- as_table.c, and x86_encode.c or the files for ARM ---- */

enum {
    MOST_OPERANDS = 3
};

struct instruction {
    const struct opcode *opcode;
    uint32_t size; /* of what it works on, in bytes */
    uint32_t count;
    struct operand operands[MOST_OPERANDS];
};

struct opcode {
    const char *name;
    void (*encode)(const struct instruction *);
    uint32_t code;
    uint32_t field;
};

/* Returns whether another follows in the same line, as after "rep". */
bool assemble_instruction(const char *name, uint32_t length);

void encode_plain(const struct instruction *it);
void encode_return(const struct instruction *it);
void encode_enter(const struct instruction *it);
void encode_arithmetic(const struct instruction *it);
void encode_move(const struct instruction *it);
void encode_address(const struct instruction *it);
void encode_test(const struct instruction *it);
void encode_one(const struct instruction *it);
void encode_step(const struct instruction *it);
void encode_shift(const struct instruction *it);
void encode_double_shift(const struct instruction *it);
void encode_multiply(const struct instruction *it);
void encode_widen(const struct instruction *it);
void encode_push(const struct instruction *it);
void encode_pop(const struct instruction *it);
void encode_jump(const struct instruction *it);
void encode_branch(const struct instruction *it);
void encode_float_memory(const struct instruction *it);
void encode_float_register(const struct instruction *it);
void encode_float_pair(const struct instruction *it);
void encode_float_status(const struct instruction *it);

/* ---- as_directive.c and as_write.c ---- */

void assemble_directive(const char *name, uint32_t length);
struct bytes write_object(void);

#endif
