/* What the shared parts of the assembler must know about ARM, and the procedures that some code
   needs: ARMv6 can't divide, and VFPv2 makes nothing larger than 32 bits. */
#include "v6.h"

#include <string.h>

const char target_name[] = "asarm";
const uint32_t target_machine = MACHINE_ARM;
const enum change_kind target_call = CHANGE_CALL_ARM;

enum {
    CALL = 0xEB000000U,
    AHEAD = 8, /* what pc is, from the instruction */
    DISTANCE_BITS = 0x00FFFFFF,
    FARTHEST = 3000, /* a number can be 4095 bytes away, and one instruction of x86 can be long */
};

/* ---- The help ---- */

static const uint32_t divide_code[] = {
    /* clang-format off */
    /* r2 and r0 by r3: one bit of the quotient at a time, but for those that must be 0 */
    0xE3520000, /* cmp r2, #0 */
    0x1A000004, /* bne */
    0xE16FCF10, /* clz ip, r0 */
    0xE1A00C10, /* lsl r0, r0, ip */
    0xE27CC020, /* rsbs ip, ip, #32 */
    0x1A000001, /* bne */
    0xE12FFF1E, /* bx lr */
    0xE3A0C020, /* mov ip, #32 */
    0xE0900000, /* adds r0, r0, r0 */
    0xE0B22002, /* adcs r2, r2, r2 */
    0x31520003, /* cmpcc r2, r3 */
    0x20422003, /* subcs r2, r2, r3 */
    0x23800001, /* orrcs r0, r0, #1 */
    0xE25CC001, /* subs ip, ip, #1 */
    0x1AFFFFF8, /* bne */
    0xE12FFF1E, /* bx lr */
    /* r0 by r3: without the signs, which are put back after */
    0xE92D4030, /* push {r4, r5, lr} */
    0xE1A04000, /* mov r4, r0 */
    0xE0205003, /* eor r5, r0, r3 */
    0xE3500000, /* cmp r0, #0 */
    0x42600000, /* rsbmi r0, r0, #0 */
    0xE3530000, /* cmp r3, #0 */
    0x42633000, /* rsbmi r3, r3, #0 */
    0xE3A02000, /* mov r2, #0 */
    0xEBFFFFE6, /* bl */
    0xE3550000, /* cmp r5, #0 */
    0x42600000, /* rsbmi r0, r0, #0 */
    0xE3540000, /* cmp r4, #0 */
    0x42622000, /* rsbmi r2, r2, #0 */
    0xE8BD8030, /* pop {r4, r5, pc} */
    /* clang-format on */
};

static const uint32_t convert_code[] = {
    /* clang-format off */
    /* d7 to r12 and r3: the higher word first, and then what is left */
    0xE92D4010, /* push {r4, lr} */
    0xE3A03000, /* mov r3, #0 */
    0xE3A0443D, /* mov r4, #1023410176 */
    0xE384460F, /* orr r4, r4, #15728640 */
    0xEC443B16, /* vmov d6, r3, r4 */
    0xEE276B06, /* vmul.f64 d6, d7, d6 */
    0xEEBC6BC6, /* vcvt.u32.f64 s12, d6 */
    0xEE16CA10, /* vmov ip, s12 */
    0xEEB86B46, /* vcvt.f64.u32 d6, s12 */
    0xE2844301, /* add r4, r4, #67108864 */
    0xEE053A10, /* vmov s10, r3 */
    0xEE054A90, /* vmov s11, r4 */
    0xEE067B45, /* vmls.f64 d7, d6, d5 */
    0xEEBC7BC7, /* vcvt.u32.f64 s14, d7 */
    0xEE173A10, /* vmov r3, s14 */
    0xE8BD8010, /* pop {r4, pc} */
    /* the same without the sign, which is put back after */
    0xE92D4030, /* push {r4, r5, lr} */
    0xEC554B17, /* vmov r4, r5, d7 */
    0xEEB07BC7, /* vabs.f64 d7, d7 */
    0xEBFFFFEB, /* bl */
    0xE3550000, /* cmp r5, #0 */
    0xA8BD8030, /* popge {r4, r5, pc} */
    0xE2733000, /* rsbs r3, r3, #0 */
    0xE2ECC000, /* rsc ip, ip, #0 */
    0xE8BD8030, /* pop {r4, r5, pc} */
    /* clang-format on */
};

static const char *const help_names[] = {
    [HELP_DIVIDE_UNSIGNED] = ".divide_unsigned",
    [HELP_DIVIDE_SIGNED] = ".divide_signed",
    [HELP_TO_UNSIGNED] = ".to_unsigned",
    [HELP_TO_SIGNED] = ".to_signed",
};
static bool help_is_used[HELP_COUNT];

static int32_t help_label(enum arm_help which)
{
    return label_find(help_names[which], (uint32_t)strlen(help_names[which]));
}

void arm_call_help(enum arm_help which)
{
    help_is_used[which] = true;
    put_distance(CALL, (struct value){.symbol = help_label(which)});
}

/* Puts two procedures in the code. The second one begins after "first" words. */
static void put_help(enum arm_help which, const uint32_t *words, uint32_t count, uint32_t first)
{
    if (!help_is_used[which] && !help_is_used[which + 1]) {
        return;
    }
    label_define(help_label(which));
    for (uint32_t i = 0; i < count; i++) {
        if (i == first) {
            label_define(help_label(which + 1));
        }
        arm_put(words[i]);
    }
}

/* ---- For the shared parts ---- */

void target_start(const char *source)
{
    arm_note_high_registers(source);
}

void target_finish(void)
{
    enum {
        FIRST_DIVISION = 16,
        FIRST_CONVERSION = 16,
    };

    current_part = PART_CODE;
    arm_put_numbers(false, 0);
    put_help(HELP_DIVIDE_UNSIGNED, divide_code, sizeof divide_code / sizeof divide_code[0],
             FIRST_DIVISION);
    put_help(HELP_TO_UNSIGNED, convert_code, sizeof convert_code / sizeof convert_code[0],
             FIRST_CONVERSION);
}

void target_before_instruction(const struct instruction *it)
{
    (void)it;
    arm_put_numbers(true, FARTHEST);
    convert_note_instruction();
}

void target_before_gap(void)
{
    arm_put_numbers(false, 0);
}

void target_note_label(int32_t label)
{
    arm_note_label(label);
}

/* There are none of these. */
void target_put_split(uint8_t *at, uint32_t number)
{
    (void)number;
    *at = 0;
    stop("an address is in two parts");
}

uint32_t target_distance(uint32_t word, uint32_t from, uint32_t to)
{
    return (word & ~(uint32_t)DISTANCE_BITS) | (((to - (from + AHEAD)) / WORD) & DISTANCE_BITS);
}

/* It is never reached. */
void target_fill_gap(struct bytes *bytes, uint32_t size)
{
    bytes_add_zeros(bytes, size);
}
