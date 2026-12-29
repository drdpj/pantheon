/* What the parts for 32-bit ARM share: ARMv6 with VFPv2, so that every Raspberry Pi can run it.

   asarm reads what pcc writes for x86, and for each instruction makes one or more of ARM's that do
   the same. x86's registers have fixed places in ARM's, chosen so that a called procedure keeps the
   same ones: ebx, esi, edi and ebp. The stack looks as on x86, too: saving ebp also saves the
   return address. So the first argument is where native programs for ARM have it. */
#ifndef ARM_H
#define ARM_H

#include "assembler.h"

/* The ones for eax and so on are in arm_register. */
enum {
    ARM_A = 0,
    ARM_C = 1,
    ARM_D = 2,
    ARM_T1 = 3, /* these three are free between two instructions of x86 */
    ARM_FRAME = 11,
    ARM_T2 = 12,
    ARM_STACK = 13,
    ARM_T3 = 14, /* the link register: a procedure saves it at once */
    ARM_PC = 15,
};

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

/* ---- arm_emit.c ---- */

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
   whether the code before this goes on here. */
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
/* Reads what is there to a register, and makes a whole word of it. */
void arm_load(uint32_t to, struct arm_place from, uint32_t size, bool has_sign);
void arm_store(uint32_t from, struct arm_place to, uint32_t size);
void arm_widen(uint32_t to, uint32_t from, uint32_t size, bool has_sign);
/* Returns the register that has an operand. That is "to" if it isn't in one, or if it is only a
   part of one. If the size is less than a word, what is above that can be anything. */
uint32_t arm_read(const struct operand *operand, uint32_t size, uint32_t to);
/* Puts a result in a register or in memory, by way of "spare". */
void arm_write(const struct operand *operand, uint32_t size, uint32_t from, uint32_t spare);
/* Looks whether ah and so on are used anywhere in the source. */
void arm_note_high_registers(const char *source);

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

/* A label that isn't inside a procedure is here. */
void arm_note_procedure(void);
void encode_stack_change(const struct instruction *it, enum arm_operation operation);

/* ---- arm_real.c ---- */

enum {
    REAL_MOST = 5, /* registers for the x87's stack. The others are free */
    REAL_T1 = 7,
    REAL_T2 = 6,
};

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

/* ---- arm_target.c ---- */

enum arm_help {
    HELP_DIVIDE_UNSIGNED, /* r2 and r0 by r3. The quotient goes to r0, and the rest to r2 */
    HELP_DIVIDE_SIGNED,   /* r0 by r3 */
    HELP_TO_UNSIGNED,     /* d7 to r12 and r3. d5 and d6 are lost */
    HELP_TO_SIGNED,
    HELP_COUNT,
};

/* Calls a procedure that goes at the end of the code, if the source needs it. */
void arm_call_help(enum arm_help which);

#endif
