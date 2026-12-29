/* What the parts for x86 share. */
#ifndef X86_H
#define X86_H

#include "assembler.h"

/* Writes the bytes that say where an operand is. "field" is another register, or part of the
   instruction. */
void put_operand(uint32_t field, const struct operand *operand);

#endif
