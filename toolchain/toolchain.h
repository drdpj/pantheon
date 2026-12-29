/* An assembler and a linker for native programs, which run in a box or on any other computer.

   as86 makes an object file from what pcc writes for x86, and link86 joins those to a program.
   asarm reads the same as as86, and makes ARM code that does the same. All are ordinary C99. The
   files are those of the port: ../../decompile/native/object.h describes them.

     store.c                 memory that grows, files, and messages
     output.c                an object file that is being made
     as_main.c               goes through the lines of a source
     as_read.c               names, numbers and expressions
     as_operand.c            %eax, $4, 8(%ebp) and so on
     as_table.c              the instructions
     as_directive.c          .long, .align and so on
     as_section.c            what is assembled so far, and the lengths of its jumps
     as_symbol.c             what has a name
     as_write.c              turns all of that into an object file
     x86_operand.c           the bytes that say where an operand is
     x86_encode.c            the bytes of an instruction
     x86_encode_other.c      the same for jumps, the x87 and the rest
     x86_target.c            how jumps and gaps are, for the files above
     arm_emit.c              ARM instructions, and the numbers that they can't hold
     arm_place.c             what x86 can do with one operand, for ARM
     arm_flags.c             x86's flags on ARM, and the jumps that look at them
     arm_whole.c             arithmetic with whole numbers
     arm_multiply.c          and multiplying, dividing and shifting
     arm_move.c              moving, the stack, calls and returns
     arm_real.c              the x87's stack in the registers for real numbers
     arm_convert.c           whole numbers from real ones, and the other way
     arm_target.c            the same for ARM as x86_target.c, and the help that some code needs
     link_main.c             what to join, from the command
     link_library.c          libraries, and what is needed from them
     link_join.c             joins the objects */
#ifndef TOOLCHAIN_H
#define TOOLCHAIN_H

#include <stdbool.h>
#include <stddef.h>
#include <stdint.h>

#include "../../decompile/native/object.h"

enum {
    /* In the objects that go to link86, but not in a program: "value" is how many zeros the symbol
       has. If several files have the same one, they share the largest. */
    SECTION_SHARED = SECTION_ZERO + 1,
    SECTION_COUNT,
};

/* ---- store.c ---- */

struct bytes {
    uint8_t *at;
    uint32_t used;
    uint32_t room;
};

/* What a message begins with, such as the name of the program and the place in a file. */
extern char message_start[];

enum {
    MESSAGE_START_SIZE = 300
};

/* Writes a message, and ends the program. */
void stop(const char *format, ...) __attribute__((noreturn, format(printf, 1, 2)));

/* Makes an array larger if it is full. "unit" is the size of one item. New items are 0. */
void *make_room(void *array, uint32_t used, uint32_t *room, size_t unit);

void bytes_add(struct bytes *to, const void *from, uint32_t count);
void bytes_add_zeros(struct bytes *to, uint32_t count);
void bytes_align(struct bytes *to, uint32_t alignment);
uint32_t word_get(const uint8_t *from);
void word_put(uint8_t *to, uint32_t word);

/* The whole of a file, with a 0 after it. */
struct bytes file_read(const char *name);
void file_write(const char *name, const struct bytes *contents);

/* ---- output.c ---- */

struct output {
    uint32_t machine;
    struct bytes code;
    struct bytes data;
    uint32_t zeros;
    struct symbol *symbols;
    uint32_t symbol_count;
    uint32_t symbol_room;
    struct change *changes;
    uint32_t change_count;
    uint32_t change_room;
    struct bytes names;
};

void output_start(struct output *output, uint32_t machine);
/* Adds a symbol, and returns its number. "name" is null if only this file can use it. */
uint32_t output_add_symbol(struct output *output, const char *name, uint32_t section,
                           uint32_t value);
void output_add_change(struct output *output, struct change change);
uint32_t output_reserve(struct output *output, uint32_t size, uint32_t alignment);
struct bytes output_file(struct output *output);

#endif
