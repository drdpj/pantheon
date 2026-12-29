/* 32-bit ARM: instructions, and the numbers that they can't hold. */
#include "v6.h"

enum {
    ALWAYS = 0xE0000000U,
    HAS_NUMBER = 1U << 25,
    SETS_FLAGS = 1U << 20,
    JUMP = 0x0A000000,
    LOAD_NEAR = 0xE59F0000U, /* ldr r0, [pc, #0] */
    AHEAD = 8,               /* what pc is, from the instruction */
    MOST_NUMBERS = 1024,
};

/* Numbers that wait for a place in the code after the instructions that load them. */
static struct {
    uint32_t used_at;
    struct value value;
} numbers[MOST_NUMBERS];

static uint32_t number_count;

void arm_put(uint32_t instruction)
{
    put_number(instruction, WORD);
}

/* ---- Numbers in an instruction ---- */

/* An instruction can hold 8 bits, turned by an even number of places. */
static bool find_number(uint32_t number, uint32_t *bits)
{
    for (uint32_t turn = 0; turn < 32; turn += 2) {
        const uint32_t low = turn == 0 ? number : (number << turn) | (number >> (32 - turn));

        if (low <= 0xFF) {
            *bits = HAS_NUMBER | (turn / 2) << 8 | low;
            return true;
        }
    }
    return false;
}

static void put_operation(enum arm_operation operation, bool sets_flags, uint32_t to,
                          uint32_t first, uint32_t second)
{
    arm_put(ALWAYS | (uint32_t)operation << 21 | (sets_flags ? SETS_FLAGS : 0) | first << 16 |
            to << 12 | second);
}

void arm_operate(enum arm_operation operation, bool sets_flags, uint32_t to, uint32_t first,
                 uint32_t second)
{
    put_operation(operation, sets_flags, to, first, second);
}

void arm_operate_shifted(enum arm_operation operation, bool sets_flags, uint32_t to, uint32_t first,
                         uint32_t second, enum arm_shift shift, uint32_t by)
{
    /* There is no shift to the right by 0: those bits mean 32. */
    put_operation(operation, sets_flags, to, first,
                  second | (by == 0 ? 0 : by << 7 | (uint32_t)shift << 5));
}

/* The same can be done with another number. ADD and SUB set the same flags, but for 0, which always
   fits as it is. */
static bool find_other(enum arm_operation *operation, uint32_t number, uint32_t *bits)
{
    static const struct {
        enum arm_operation is;
        enum arm_operation other;
        bool is_negative; /* or else every bit is the opposite */
    } pairs[] = {
        {ARM_ADD, ARM_SUB, true},  {ARM_CMP, ARM_CMN, true},  {ARM_ADC, ARM_SBC, false},
        {ARM_AND, ARM_BIC, false}, {ARM_MOV, ARM_MVN, false},
    };

    for (uint32_t i = 0; i < sizeof pairs / sizeof pairs[0]; i++) {
        const bool is_first = pairs[i].is == *operation;

        if ((is_first || pairs[i].other == *operation) &&
            find_number(pairs[i].is_negative ? 0 - number : ~number, bits)) {
            *operation = is_first ? pairs[i].other : pairs[i].is;
            return true;
        }
    }
    return false;
}

void arm_operate_number(enum arm_operation operation, bool sets_flags, uint32_t to, uint32_t first,
                        uint32_t number, uint32_t spare)
{
    uint32_t bits = 0;

    if (find_number(number, &bits) || find_other(&operation, number, &bits)) {
        put_operation(operation, sets_flags, to, first, bits);
        return;
    }
    arm_load_number(spare, (struct value){.symbol = NO_SYMBOL, .extra = number});
    put_operation(operation, sets_flags, to, first, spare);
}

/* ---- Loading ---- */

void arm_move(uint32_t to, uint32_t from)
{
    if (to != from) {
        arm_operate(ARM_MOV, false, to, 0, from);
    }
}

void arm_load_number(uint32_t to, struct value value)
{
    enum arm_operation operation = ARM_MOV;
    uint32_t bits = 0;

    if (value.symbol == NO_SYMBOL &&
        (find_number(value.extra, &bits) || find_other(&operation, value.extra, &bits))) {
        put_operation(operation, false, to, 0, bits);
        return;
    }
    if (number_count == MOST_NUMBERS) {
        stop("there are too many numbers near each other");
    }
    numbers[number_count].used_at = parts[PART_CODE].bytes.used;
    numbers[number_count].value = value;
    number_count++;
    arm_put(LOAD_NEAR | to << 12);
}

void arm_load_plain(uint32_t to, uint32_t number)
{
    arm_load_number(to, (struct value){.symbol = NO_SYMBOL, .extra = number});
}

void arm_add_number(uint32_t to, uint32_t from, uint32_t number)
{
    const bool is_less = number > 0x7FFFFFFF;
    const enum arm_operation operation = is_less ? ARM_SUB : ARM_ADD;

    number = is_less ? 0 - number : number;
    if (number == 0) {
        arm_move(to, from);
    }
    while (number != 0) {
        uint32_t low = 0;
        uint32_t bits = 0;

        while ((number >> low & 3) == 0) {
            low += 2;
        }
        const uint32_t piece = number & (0xFFU << low);
        (void)find_number(piece, &bits);
        put_operation(operation, false, to, from, bits);
        from = to;
        number -= piece;
    }
}

/* ---- Jumps ---- */

void arm_jump(enum arm_condition condition, struct value to)
{
    put_distance((uint32_t)condition << 28 | JUMP, to);
}

void arm_skip(enum arm_condition condition)
{
    arm_put((uint32_t)condition << 28 | JUMP); /* to 8 bytes further */
}

/* ---- The numbers that wait ---- */

/* Returns which number before this one is the same, or this one. */
static uint32_t find_same(uint32_t number)
{
    for (uint32_t i = 0; i < number; i++) {
        if (numbers[i].value.symbol == numbers[number].value.symbol &&
            numbers[i].value.extra == numbers[number].value.extra) {
            return i;
        }
    }
    return number;
}

void arm_put_numbers(bool is_reached, uint32_t most)
{
    static uint32_t places[MOST_NUMBERS];
    struct bytes *const code = &parts[PART_CODE].bytes;
    const enum part part = current_part;

    if (number_count == 0 || code->used - numbers[0].used_at < most) {
        return;
    }
    current_part = PART_CODE;
    const uint32_t jump = code->used;
    if (is_reached) {
        arm_put(0);
    }
    for (uint32_t i = 0; i < number_count; i++) {
        const uint32_t same = find_same(i);

        places[i] = same == i ? code->used : places[same];
        if (same == i) {
            put_value(numbers[i].value);
        }
        uint8_t *const load = code->at + numbers[i].used_at;
        word_put(load, word_get(load) | (places[i] - (numbers[i].used_at + AHEAD)));
    }
    if (is_reached) {
        word_put(code->at + jump,
                 (uint32_t)ARM_ALWAYS << 28 | JUMP | ((code->used - (jump + AHEAD)) / WORD));
    }
    number_count = 0;
    current_part = part;
}
