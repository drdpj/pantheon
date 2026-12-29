/* What the shared parts of the assembler must know about x86. */
#include "x86.h"

const char target_name[] = "as86";
const uint32_t target_machine = MACHINE_X86;
const enum change_kind target_call = CHANGE_CALL_X86;

void target_start(const char *source)
{
    (void)source;
}

void target_finish(void)
{
}

void target_before_instruction(const struct instruction *it)
{
    (void)it;
}

void target_note_label(int32_t label)
{
    (void)label;
}

void target_before_gap(void)
{
}

/* The distance is from the end of the word. */
uint32_t target_distance(uint32_t word, uint32_t from, uint32_t to)
{
    (void)word;
    return to - (from + 4);
}

/* Nothing for x86 has an address in two parts. */
void target_put_split(uint8_t *at, uint32_t number)
{
    (void)number;
    *at = 0;
    stop("an address is in two parts");
}

/* With instructions that do nothing, though they are never reached. */
void target_fill_gap(struct bytes *bytes, uint32_t size)
{
    static const uint8_t nothing[][3] = {{0x90}, {0x66, 0x90}, {0x8D, 0x76, 0x00}};

    for (; size > 3; size--) {
        bytes_add(bytes, nothing[0], 1);
    }
    if (size != 0) {
        bytes_add(bytes, nothing[size - 1], size);
    }
}
