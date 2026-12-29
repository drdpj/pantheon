/* The instructions: those that pcc writes, and the few that ../pcc/library needs. */
#include "assembler.h"

#include <string.h>

enum {
    REPEAT = 0xF3,
};

/* The names here have no letter for the size, unless there is only one, or the letters mean
   something else. What the numbers are depends on the function: x86_encode.c. */
static const struct opcode opcodes[] = {
    {"mov", encode_move, 0, 0},
    {"lea", encode_address, 0x8D, 0},
    {"push", encode_push, 0, 0},
    {"pop", encode_pop, 0, 0},
    {"add", encode_arithmetic, 0, 0},
    {"or", encode_arithmetic, 0, 1},
    {"adc", encode_arithmetic, 0, 2},
    {"sbb", encode_arithmetic, 0, 3},
    {"and", encode_arithmetic, 0, 4},
    {"sub", encode_arithmetic, 0, 5},
    {"xor", encode_arithmetic, 0, 6},
    {"cmp", encode_arithmetic, 0, 7},
    {"test", encode_test, 0, 0},
    {"not", encode_one, 0xF6, 2},
    {"neg", encode_one, 0xF6, 3},
    {"mul", encode_one, 0xF6, 4},
    {"div", encode_one, 0xF6, 6},
    {"idiv", encode_one, 0xF6, 7},
    {"imul", encode_multiply, 0, 0},
    {"inc", encode_step, 0x40, 0},
    {"dec", encode_step, 0x48, 1},
    {"shl", encode_shift, 0, 4},
    {"sal", encode_shift, 0, 4},
    {"shr", encode_shift, 0, 5},
    {"sar", encode_shift, 0, 7},
    {"shld", encode_double_shift, 0xA4, 0},
    {"shrd", encode_double_shift, 0xAC, 0},
    {"movzbw", encode_widen, 0xB6, 2},
    {"movzbl", encode_widen, 0xB6, 4},
    {"movzwl", encode_widen, 0xB7, 4},
    {"movsbw", encode_widen, 0xBE, 2},
    {"movsbl", encode_widen, 0xBE, 4},
    {"movswl", encode_widen, 0xBF, 4},
    {"call", encode_jump, 0xE8, 2},
    {"jmp", encode_jump, 0xEB, 4},
    {"ja", encode_branch, 0x77, 0},
    {"jae", encode_branch, 0x73, 0},
    {"jb", encode_branch, 0x72, 0},
    {"jbe", encode_branch, 0x76, 0},
    {"je", encode_branch, 0x74, 0},
    {"jg", encode_branch, 0x7F, 0},
    {"jge", encode_branch, 0x7D, 0},
    {"jl", encode_branch, 0x7C, 0},
    {"jle", encode_branch, 0x7E, 0},
    {"jne", encode_branch, 0x75, 0},
    {"jnp", encode_branch, 0x7B, 0},
    {"jns", encode_branch, 0x79, 0},
    {"jnz", encode_branch, 0x75, 0},
    {"jp", encode_branch, 0x7A, 0},
    {"js", encode_branch, 0x78, 0},
    {"jz", encode_branch, 0x74, 0},
    {"enter", encode_enter, 0xC8, 0},
    {"leave", encode_plain, 0xC9, 0},
    {"ret", encode_return, 0xC3, 0},
    {"cltd", encode_plain, 0x99, 0},
    {"sahf", encode_plain, 0x9E, 0},
    {"rep", encode_plain, REPEAT, 0},
    {"movsb", encode_plain, 0xA4, 0},
    {"movsw", encode_plain, 0x66A5, 0},
    {"movsl", encode_plain, 0xA5, 0},
    {"flds", encode_float_memory, 0xD9, 0},
    {"fldl", encode_float_memory, 0xDD, 0},
    {"fldt", encode_float_memory, 0xDB, 5},
    {"fsts", encode_float_memory, 0xD9, 2},
    {"fstl", encode_float_memory, 0xDD, 2},
    {"fstps", encode_float_memory, 0xD9, 3},
    {"fstpl", encode_float_memory, 0xDD, 3},
    {"fstpt", encode_float_memory, 0xDB, 7},
    {"fild", encode_float_memory, 0xDF, 0},
    {"fildl", encode_float_memory, 0xDB, 0},
    {"fildq", encode_float_memory, 0xDF, 5},
    {"fistpl", encode_float_memory, 0xDB, 3},
    {"fistpq", encode_float_memory, 0xDF, 7},
    {"fadds", encode_float_memory, 0xD8, 0},
    {"faddl", encode_float_memory, 0xDC, 0},
    {"fmuls", encode_float_memory, 0xD8, 1},
    {"fmull", encode_float_memory, 0xDC, 1},
    {"fsubs", encode_float_memory, 0xD8, 4},
    {"fsubl", encode_float_memory, 0xDC, 4},
    {"fsubrs", encode_float_memory, 0xD8, 5},
    {"fsubrl", encode_float_memory, 0xDC, 5},
    {"fdivs", encode_float_memory, 0xD8, 6},
    {"fdivl", encode_float_memory, 0xDC, 6},
    {"fdivrs", encode_float_memory, 0xD8, 7},
    {"fdivrl", encode_float_memory, 0xDC, 7},
    {"fldcw", encode_float_memory, 0xD9, 5},
    {"fnstcw", encode_float_memory, 0xD9, 7},
    {"fnstsw", encode_float_status, 0xDFE0, 0},
    {"fld", encode_float_register, 0xD9C0, 0},
    {"fstp", encode_float_register, 0xDDD8, 0},
    {"fxch", encode_float_register, 0xD9C8, 1},
    {"faddp", encode_float_pair, 0xDEC0, 1},
    {"fmulp", encode_float_pair, 0xDEC8, 1},
    /* The names of these are the wrong way round, as in every assembler with this notation. */
    {"fsubp", encode_float_pair, 0xDEE0, 1},
    {"fsubrp", encode_float_pair, 0xDEE8, 1},
    {"fdivp", encode_float_pair, 0xDEF0, 1},
    {"fdivrp", encode_float_pair, 0xDEF8, 1},
    {"fucomip", encode_float_pair, 0xDFE8, 1},
    {"fucompp", encode_plain, 0xDAE9, 0},
    {"fchs", encode_plain, 0xD9E0, 0},
};

static const struct opcode *find(const char *name, uint32_t length)
{
    for (uint32_t i = 0; i < sizeof opcodes / sizeof opcodes[0]; i++) {
        if (opcodes[i].name[0] == name[0] && strlen(opcodes[i].name) == length &&
            memcmp(opcodes[i].name, name, length) == 0) {
            return &opcodes[i];
        }
    }
    return NULL;
}

static uint32_t size_of_letter(char letter)
{
    switch (letter) {
    case 'b':
        return 1;
    case 'w':
        return 2;
    case 'l':
        return 4;
    default:
        return 0;
    }
}

/* If the name doesn't say the size, a register does. A shift's first operand isn't what it works
   on, so the last one that is a register counts. */
static uint32_t size_of_operands(const struct instruction *it)
{
    uint32_t size = 4;

    for (uint32_t i = 0; i < it->count; i++) {
        if (it->operands[i].kind == OPERAND_REGISTER) {
            size = it->operands[i].size;
        }
    }
    return size;
}

bool assemble_instruction(const char *name, uint32_t length)
{
    struct instruction it = {.opcode = find(name, length)};

    if (!it.opcode && length > 1) {
        it.size = size_of_letter(name[length - 1]);
        it.opcode = it.size != 0 ? find(name, length - 1) : NULL;
    }
    if (!it.opcode) {
        stop("there is no instruction %.*s here", (int)length, name);
    }
    skip_spaces();
    if (it.opcode->code == REPEAT) {
        encode_plain(&it);
        return *next != 0;
    }
    while (*next != 0 && it.count < MOST_OPERANDS) {
        it.operands[it.count] = read_operand();
        it.count++;
        if (!skip_over(',')) {
            break;
        }
    }
    if (it.size == 0) {
        it.size = size_of_operands(&it);
    }
    target_before_instruction(&it);
    it.opcode->encode(&it);
    return false;
}
