/* What the kernel asks of the processor. */
#include "../kernel.h"

/* The number is in box/start.S and tests/rogue/start.S too. */
_Static_assert(CALL_END_INTERRUPT == 27, "the start files have the old number");
_Static_assert(sizeof(struct registers) == (REGISTER_COUNT + 3) * sizeof(uintptr_t), "see boot*.S");

/* What the flags must be for a box, and which of them it may change. */
#ifdef __aarch64__
static const uint32_t FLAGS_OF_BOX = 0;
static const uint32_t CHANGED_BY_BOX = 0xF0000000;
#else
static const uint32_t FLAGS_OF_BOX = 0x10;
static const uint32_t CHANGED_BY_BOX = 0xF80F0220;
#endif

enum {
    NOT_ALLOWED = 1 << 7, /* in the flags of a frame: interrupts were held */
};

/* ---- Boxes ---- */

void machine_begin(struct box *box)
{
    const struct registers first = {
        .pc = box->image->start,
        .sp = box->image->stack,
        .flags = FLAGS_OF_BOX,
    };
    const struct float_state floats = {{0}};

    box->registers = first;
    box->floats = floats;
}

/* A box can have any number in its SP. The frame must be where a word can be. */
bool machine_interrupt(struct box *box, uint32_t number, uint32_t error)
{
    struct registers *registers = &box->registers;
    struct interrupt_frame frame = {
        .pc = registers->pc,
        .flags = registers->flags | (box->shared->allowed != 0 ? 0u : (uint32_t)NOT_ALLOWED),
    };
    const uint32_t place = (uint32_t)(registers->sp - sizeof frame);

    (void)error;
    if (place % 4 != 0 || !space_prepare(&box->space, place, sizeof frame, true)) {
        return false;
    }
    copy_bytes(frame.r, registers->r, sizeof frame.r);
    space_use(&box->space);
    copy_bytes((void *)(uintptr_t)place, &frame, sizeof frame);
    registers->sp = place;
    registers->pc = box->image->interrupt;
    registers->flags = FLAGS_OF_BOX;
    registers->r[0] = place;
    registers->r[1] = number;
    return true;
}

void machine_end_interrupt(struct box *box, uint32_t address)
{
    struct registers *registers = &box->registers;
    struct interrupt_frame frame;

    if (!space_prepare(&box->space, address, sizeof frame, false)) {
        machine_set_result(box, CALL_REFUSED);
        return;
    }
    copy_bytes(&frame, (const void *)(uintptr_t)address, sizeof frame);
    copy_bytes(registers->r, frame.r, sizeof frame.r);
    registers->sp = address + sizeof frame;
    registers->pc = frame.pc;
    registers->flags = (frame.flags & CHANGED_BY_BOX) | FLAGS_OF_BOX;
    box->shared->allowed = (frame.flags & NOT_ALLOWED) == 0;
}

struct call_arguments machine_get_call(const struct box *box)
{
    const uintptr_t *r = box->registers.r;
    const struct call_arguments is = {
        (uint32_t)r[0], (uint32_t)r[1], (uint32_t)r[2], (uint32_t)r[3], (uint32_t)r[4],
    };

    return is;
}

void machine_set_result(struct box *box, int32_t result)
{
    box->registers.r[0] = (uint32_t)result;
}

/* ---- The processor ---- */

void machine_keep_floats(struct float_state *floats)
{
    boot_keep_floats(floats);
}

void machine_use_floats(const struct float_state *floats)
{
    boot_use_floats(floats);
}

void machine_use_directory(const entry_t *directory)
{
    tables_use(memory_physical(directory ? directory : tables_none));
}

/* It is only for a box, and begins with nothing. The page may still be in the cache. */
void machine_begin_directory(entry_t *directory)
{
    for (uint32_t i = 0; i < DIRECTORY_COUNT; i++) {
        entry_clear(directory_entry(directory, i));
    }
}

/* The program is in the cache for data. It must go to memory, and what the other cache has must
   go. */
void machine_sync_code(uint32_t address, uint32_t length)
{
    enum {
        LINE_AT_LEAST = 32,
    };

    for (uint32_t at = address & ~(LINE_AT_LEAST - 1u); at < address + length;
         at += LINE_AT_LEAST) {
#ifdef __aarch64__
        __asm__ volatile("dc cvau, %0" : : "r"((uintptr_t)at) : "memory");
#else
        __asm__ volatile("mcr p15, 0, %0, c7, c10, 1" : : "r"(at) : "memory");
#endif
    }
#ifdef __aarch64__
    __asm__ volatile("dsb ish; ic iallu; dsb ish; isb" : : : "memory");
#else
    __asm__ volatile("mcr p15, 0, %0, c7, c10, 4; mcr p15, 0, %0, c7, c5, 0; "
                     "mcr p15, 0, %0, c7, c5, 6; mcr p15, 0, %0, c7, c10, 4; "
                     "mcr p15, 0, %0, c7, c5, 4"
                     :
                     : "r"(0)
                     : "memory");
#endif
}

/* The processor can wait for an interrupt without being interrupted by it. The first Pi's takes WFI
   as nothing, and has the other way. The later ones take that as nothing. */
void machine_wait(void)
{
#ifdef __aarch64__
    __asm__ volatile("dsb sy; wfi" : : : "memory");
#else
    __asm__ volatile("mcr p15, 0, %0, c7, c10, 4; wfi; mcr p15, 0, %0, c7, c0, 4"
                     :
                     : "r"(0)
                     : "memory");
#endif
    interrupts_take();
}

_Noreturn void machine_halt(void)
{
    for (;;) {
        __asm__ volatile("wfi" : : : "memory");
    }
}
