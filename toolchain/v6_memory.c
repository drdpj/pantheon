/* 32-bit ARM: memory, the stack, and parts of registers. */
#include "v6.h"

enum {
    IS_AHEAD = 1U << 23, /* the offset is added, and not taken away */
};

bool arm_offset_fits(int32_t offset, uint32_t reach, uint32_t unit)
{
    const uint32_t size = offset < 0 ? 0 - (uint32_t)offset : (uint32_t)offset;

    return size < reach && size % unit == 0;
}

void arm_widen(uint32_t to, uint32_t from, uint32_t size, bool has_sign)
{
    const uint32_t code = size == BYTE ? 0xE6AF0070U : 0xE6BF0070U; /* sxtb and sxth */

    if (size == WORD) {
        arm_move(to, from);
    } else {
        arm_put(code | (has_sign ? 0 : 1U << 22) | to << 12 | from);
    }
}

void arm_insert_byte(uint32_t to, uint32_t from, uint32_t shift, uint32_t spare)
{
    arm_widen(spare, from, BYTE, false);
    arm_operate_number(ARM_BIC, false, to, to, 0xFFU << shift, spare);
    arm_operate_shifted(ARM_ORR, false, to, to, spare, ARM_LSL, shift);
}

/* The bits of an address, for a word or a byte. */
static uint32_t address_bits(struct arm_place place)
{
    const uint32_t base = place.base << 16;

    return place.offset < 0 ? base | (0 - (uint32_t)place.offset)
                            : base | IS_AHEAD | (uint32_t)place.offset;
}

/* The same for those that hold the offset in two parts. */
static uint32_t half_address_bits(struct arm_place place)
{
    const uint32_t bits = address_bits(place);

    return (bits & ~0xFFU) | (bits & 0xF0) << 4 | (bits & 0x0F);
}

void arm_load(uint32_t to, struct arm_place from, uint32_t size, bool has_sign)
{
    if (size == WORD) {
        arm_put(0xE5100000U | address_bits(from) | to << 12);
    } else if (size == BYTE && !has_sign) {
        arm_put(0xE5500000U | address_bits(from) | to << 12);
    } else {
        const uint32_t of_short = has_sign ? 0xF0 : 0xB0;
        const uint32_t kind = size == BYTE ? 0xD0 : of_short;

        arm_put(0xE1500000U | half_address_bits(from) | to << 12 | kind);
    }
}

void arm_store(uint32_t from, struct arm_place to, uint32_t size)
{
    if (size == SHORT) {
        arm_put(0xE14000B0U | half_address_bits(to) | from << 12);
    } else {
        arm_put((size == WORD ? 0xE5000000U : 0xE5400000U) | address_bits(to) | from << 12);
    }
}

/* ---- The stack ---- */

void arm_push(uint32_t from)
{
    arm_put(0xE52D0004U | from << 12);
}

void arm_pop(uint32_t to)
{
    arm_put(0xE49D0004U | to << 12);
}

void arm_push_frame(void)
{
    arm_put(0xE92D4800U); /* push {r11, lr} */
}

void arm_pop_frame(void)
{
    arm_put(0xE8BD4800U);
}

/* ---- Copying ---- */

void arm_copy(uint32_t size, bool repeats)
{
    static const uint32_t loads[] = {
        [BYTE] = 0x14D53001,
        [SHORT] = 0x10D530B2,
        [WORD] = 0x14953004,
    };
    static const uint32_t stores[] = {
        [BYTE] = 0x14C63001,
        [SHORT] = 0x10C630B2,
        [WORD] = 0x14863004,
    };

    enum {
        NOT_THE_CONDITION = 0x0FFFFFFF,
    };

    if (repeats) {
        arm_operate_number(ARM_CMP, true, 0, ARM_C, 0, ARM_T1);
        arm_put(loads[size]);
        arm_put(stores[size]);
        arm_put(0x12511001); /* subsne r1, r1, #1 */
        arm_put(0x1AFFFFFB); /* bne, to the load */
    } else {
        arm_put(0xE0000000U | (loads[size] & NOT_THE_CONDITION));
        arm_put(0xE0000000U | (stores[size] & NOT_THE_CONDITION));
    }
}
