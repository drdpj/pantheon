/* What the shared parts of the assembler must know about AArch64. */
#include "a64.h"

const char target_name[] = "asa64";
const uint32_t target_machine = MACHINE_A64;
const enum change_kind target_call = CHANGE_CALL_A64;

enum {
    IS_BRANCH = 0x54, /* the highest byte of one with a condition */
    BRANCH_BITS = 0x7FFFF,
    JUMP_BITS = 0x3FFFFFF,
    HALF_BITS = 0xFFFFU << 5,
};

void target_start(const char *source)
{
    arm_note_high_registers(source);
}

void target_finish(void)
{
}

void target_before_instruction(const struct instruction *it)
{
    a64_settle_flags(it);
    convert_note_instruction();
}

void target_before_gap(void)
{
}

void target_note_label(int32_t label)
{
    arm_note_label(label);
}

uint32_t target_distance(uint32_t word, uint32_t from, uint32_t to)
{
    const uint32_t distance = to - from;

    if (word >> 24 != IS_BRANCH) {
        return (word & ~(uint32_t)JUMP_BITS) | ((distance / WORD) & JUMP_BITS);
    }
    if (distance + 0x100000 > 0x1FFFFF) {
        stop("a jump is too far for this processor");
    }
    return word | ((distance / WORD) & BRANCH_BITS) << 5;
}

void a64_split(uint32_t pair[2], uint32_t number)
{
    pair[0] = (number & 0xFFFF) << 5;
    pair[1] = (number >> 16) << 5;
}

void target_put_split(uint8_t *at, uint32_t number)
{
    uint32_t pair[2];

    a64_split(pair, number);
    for (uint32_t i = 0; i < 2; i++) {
        uint8_t *const place = at + ((size_t)i * WORD);

        word_put(place, (word_get(place) & ~(uint32_t)HALF_BITS) | pair[i]);
    }
}

/* It is never reached. */
void target_fill_gap(struct bytes *bytes, uint32_t size)
{
    bytes_add_zeros(bytes, size);
}
