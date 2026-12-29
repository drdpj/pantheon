/* What the parts for ARM share.

   asarm and asa64 read what pcc writes for x86, and for each instruction make one or more of ARM's
   that do the same. asarm is for 32-bit code: ARMv6 with VFPv2, so that every Raspberry Pi can run
   it. asa64 is for AArch64, and is compiled with ARM_64 defined. The files arm_*.c are for both,
   v6_*.c have what is only in 32-bit code, and a64_*.c the same for AArch64.
 x86's registers have fixed places in ARM's, chosen so that a called procedure keeps the
   same ones: ebx, esi, edi and ebp. The stack looks as on x86, too: saving ebp also saves the
   return address. So the first argument is where native programs for ARM have it. */
#ifndef ARM_H
#define ARM_H

#include "assembler.h"

/* Where x86's registers are, and three that are free between two of its instructions. */
#ifdef ARM_64
enum {
    ARM_A = 0,
    ARM_C = 1,
    ARM_D = 2,
    ARM_T1 = 9,
    ARM_T2 = 10,
    ARM_T3 = 11,
    ARM_B = 19,
    ARM_SOURCE = 20,
    ARM_TARGET = 21,
    ARM_FRAME = 29,
    ARM_LINK = 30,
    ARM_STACK = 31, /* or 0, in some instructions */
};
#else
enum {
    ARM_A = 0,
    ARM_C = 1,
    ARM_D = 2,
    ARM_T1 = 3,
    ARM_B = 4,
    ARM_SOURCE = 5,
    ARM_TARGET = 6,
    ARM_FRAME = 11,
    ARM_T2 = 12,
    ARM_STACK = 13,
    ARM_T3 = 14, /* the link register: a procedure saves it at once */
    ARM_LINK = ARM_T3,
};
#endif

enum arm_condition {
    ARM_EQ,
    ARM_NE,
    ARM_CS,
    ARM_CC,
    ARM_MI,
    ARM_PL,
    ARM_VS,
    ARM_VC,
    ARM_HI,
    ARM_LS,
    ARM_GE,
    ARM_LT,
    ARM_GT,
    ARM_LE,
    ARM_ALWAYS,
};

/* Instructions that work on two numbers, with their own codes. */
enum arm_operation {
    ARM_AND = 0,
    ARM_EOR = 1,
    ARM_SUB = 2,
    ARM_RSB = 3,
    ARM_ADD = 4,
    ARM_ADC = 5,
    ARM_SBC = 6,
    ARM_TST = 8,
    ARM_CMP = 10,
    ARM_CMN = 11,
    ARM_ORR = 12,
    ARM_MOV = 13,
    ARM_BIC = 14,
    ARM_MVN = 15,
};

enum arm_shift {
    ARM_LSL,
    ARM_LSR,
    ARM_ASR,
};

enum {
    WORD = 4,
    SHORT = 2,
    BYTE = 1,
};

/* ---- v6_emit.c, or a64_emit.c ---- */

void arm_put(uint32_t instruction);
/* With a register as the second number, which can be shifted by 0 to 31. */
void arm_operate(enum arm_operation operation, bool sets_flags, uint32_t to, uint32_t first,
                 uint32_t second);
void arm_operate_shifted(enum arm_operation operation, bool sets_flags, uint32_t to, uint32_t first,
                         uint32_t second, enum arm_shift shift, uint32_t by);
/* With a number. If it doesn't fit, it goes by way of "spare". */
void arm_operate_number(enum arm_operation operation, bool sets_flags, uint32_t to, uint32_t first,
                        uint32_t number, uint32_t spare);
void arm_move(uint32_t to, uint32_t from); /* nothing if they are the same */
void arm_load_number(uint32_t to, struct value value);
void arm_load_plain(uint32_t to, uint32_t number);
/* Sets no flags, and needs no other register. */
void arm_add_number(uint32_t to, uint32_t from, uint32_t number);
void arm_jump(enum arm_condition condition, struct value to);
void arm_skip(enum arm_condition condition); /* the next instruction */
/* Puts the numbers that didn't fit in the code, if they will soon be too far away. "is_reached" is
   whether the code before this goes on here. AArch64 needs none. */
void arm_put_numbers(bool is_reached, uint32_t most);

/* ---- arm_place.c ---- */

struct arm_place {
    uint32_t base;
    int32_t offset;
};

bool arm_is_high(const struct operand *operand); /* ah and so on */
uint32_t arm_register(const struct operand *operand);
/* Works out where an operand in memory is, with "spare" if it needs one. The offset is a multiple
   of "unit", and less than "reach". */
struct arm_place arm_find(const struct operand *operand, uint32_t spare, uint32_t reach,
                          uint32_t unit);
/* Returns the register that has an operand. That is "to" if it isn't in one, or if it is only a
   part of one. If the size is less than a word, what is above that can be anything. */
uint32_t arm_read(const struct operand *operand, uint32_t size, uint32_t to);
/* Puts a result in a register or in memory, by way of "spare". */
void arm_write(const struct operand *operand, uint32_t size, uint32_t from, uint32_t spare);
/* Looks whether ah and so on are used anywhere in the source. */
void arm_note_high_registers(const char *source);

/* ---- v6_memory.c, or a64_memory.c ---- */

bool arm_offset_fits(int32_t offset, uint32_t reach, uint32_t unit);
/* Reads what is there to a register, and makes a whole word of it. */
void arm_load(uint32_t to, struct arm_place from, uint32_t size, bool has_sign);
void arm_store(uint32_t from, struct arm_place to, uint32_t size);
void arm_widen(uint32_t to, uint32_t from, uint32_t size, bool has_sign);
/* Changes one byte of a register that may have something in the others. */
void arm_insert_byte(uint32_t to, uint32_t from, uint32_t shift, uint32_t spare);
void arm_push(uint32_t from);
void arm_pop(uint32_t to);
/* The frame's register and the return address, which have a word each. */
void arm_push_frame(void);
void arm_pop_frame(void);
/* Copies a word, a short or a byte from esi to edi, or ecx of them. */
void arm_copy(uint32_t size, bool repeats);

/* ---- v6_whole.c, or a64_whole.c ---- */

void arm_turn_carry(void);
void arm_multiply(uint32_t to, uint32_t a, uint32_t b);
/* Multiplies eax. The result has 64 bits, in edx and eax. */
void arm_multiply_long(uint32_t by, bool has_sign);
/* Divides edx and eax by the first free register. The quotient goes to eax, and the rest to edx. */
void arm_divide(bool has_sign);
/* By cl. This sets the flags. */
void arm_shift_by_c(uint32_t to, uint32_t from, enum arm_shift kind);
/* The same, with what comes in from another register. The result is in the first free one. */
void arm_double_shift_by_c(uint32_t from, uint32_t other, enum arm_shift kind);
void arm_call(struct value to);
void arm_go(uint32_t to, bool is_call); /* to where a register says */
void arm_return(void);

/* ---- v6_real.c, or a64_real.c ---- */

enum real_operation {
    REAL_ADD,
    REAL_MULTIPLY,
    REAL_SUBTRACT,
    REAL_DIVIDE,
};

void real_operate(enum real_operation operation, uint32_t to, uint32_t a, uint32_t b);
void real_move(uint32_t to, uint32_t from);
void real_negate(uint32_t number);
void real_compare(uint32_t a, uint32_t b); /* sets the flags */
/* In memory a real number can be a double or a single one, and in a register it is a double. */
void real_load(uint32_t to, struct arm_place from, bool is_double);
void real_store(uint32_t from, struct arm_place to, bool is_double);
void real_from_word(uint32_t to, uint32_t from);
void real_to_word(uint32_t to, uint32_t from);
void real_from_long(uint32_t to, const struct operand *from, bool has_sign);
void real_store_long(uint32_t from, const struct operand *to, bool has_sign);

/* ---- arm_flags.c ---- */

/* What the flags are from. x86's carry is the opposite of ARM's after a subtraction. */
enum arm_flags {
    FLAGS_NONE,
    FLAGS_SUM,        /* the carry is the same */
    FLAGS_DIFFERENCE, /* the carry is the other way round */
    FLAGS_STEP,       /* inc and dec have no carry */
    FLAGS_LOGIC,      /* no carry, and it doesn't overflow. ARM's say nothing of these */
    FLAGS_REAL,       /* a comparison of real numbers */
};

extern enum arm_flags arm_flags;

/* Makes the carry what an instruction wants, before one that uses it. */
void arm_want_carry(enum arm_flags wanted);

/* ---- arm_whole.c ---- */

void encode_negate(const struct instruction *it);
void encode_not(const struct instruction *it);

/* ---- arm_move.c ---- */

/* A label is here in the code. */
void arm_note_label(int32_t label);
void encode_stack_change(const struct instruction *it, enum arm_operation operation);

/* ---- arm_real.c ---- */

/* Registers for the x87's stack, and those that are free. */
#ifdef ARM_64
enum {
    REAL_MOST = 8,
    REAL_T1 = 16,
};
#else
enum {
    REAL_MOST = 5,
    REAL_T2 = 6,
    REAL_T1 = 7,
};
#endif

/* The register of st(number), after making sure that there is one. */
uint32_t real_register(uint32_t number);
uint32_t real_push(void); /* returns the new one */
void real_pop(void);
void real_note_jump(struct value to);
void real_note_end(void); /* the code before this doesn't go on */
void real_note_label(int32_t label);
void real_note_call(void);

/* ---- arm_convert.c ---- */

void convert_to_real(const struct instruction *it);
void convert_to_whole(const struct instruction *it);
/* x86 changes how the x87 rounds to turn a real number into a whole one. */
void convert_note_control(const struct instruction *it);
void convert_note_byte(const struct instruction *it);
/* Returns whether an instruction is a part of making an unsigned number, which isn't needed here.
 */
bool convert_leaves_out(const struct instruction *it);
void convert_note_instruction(void);
void convert_note_branch(void);
/* If an addition here is a part of reading an unsigned number, does that, and returns true. */
bool convert_makes_unsigned(void);

#endif
