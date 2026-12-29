/* What the kernel asks of the processor. */
#include "../kernel.h"

enum {
    USER_CODE = 0x1B,
    USER_DATA = 0x23,
    INTERRUPTS_ON = 0x200, /* in EFLAGS */
    ALWAYS_SET = 0x002,
    CHANGED_BY_BOX = 0xCD5, /* the flags that say what the last instruction found */
};

/* ---- Boxes ---- */

void machine_begin(struct box *box)
{
    const struct registers first = {
        .eip = box->image->start,
        .cs = USER_CODE,
        .eflags = INTERRUPTS_ON | ALWAYS_SET,
        .esp = box->image->stack,
        .ss = USER_DATA,
    };
    /* These are the x87's state after FNINIT. */
    const struct float_state floats = {{0xFFFF037F, 0xFFFF0000, 0xFFFFFFFF}};

    box->registers = first;
    box->floats = floats;
}

/* Puts the words on the box's stack that the processor puts there for a kernel. If the box may not
   be interrupted, the flags on the stack say so, and its entry leaves it that way. */
bool machine_interrupt(struct box *box, uint32_t number, uint32_t error)
{
    struct registers *registers = &box->registers;
    const uint32_t flags = box->shared->allowed != 0 ? registers->eflags
                                                     : registers->eflags & ~(uint32_t)INTERRUPTS_ON;
    const uint32_t words[] = {number, error, registers->eip, registers->cs, flags};
    const uint32_t place = registers->esp - sizeof words;

    if (!space_prepare(&box->space, place, sizeof words, true)) {
        return false;
    }
    space_use(&box->space);
    copy_bytes((void *)(uintptr_t)place, words, sizeof words);
    registers->esp = place;
    registers->eip = box->image->interrupt;
    registers->eflags = (registers->eflags & CHANGED_BY_BOX) | INTERRUPTS_ON | ALWAYS_SET;
    return true;
}

/* A box here ends an interrupt with an IRET, and doesn't need this. */
void machine_end_interrupt(struct box *box, uint32_t address)
{
    (void)address;
    machine_set_result(box, CALL_REFUSED);
}

struct call_arguments machine_get_call(const struct box *box)
{
    const struct registers *registers = &box->registers;
    const struct call_arguments is = {
        registers->eax, registers->ebx, registers->ecx, registers->edx, registers->esi,
    };

    return is;
}

void machine_set_result(struct box *box, int32_t result)
{
    box->registers.eax = (uint32_t)result;
}

/* ---- The processor ---- */

void machine_keep_floats(struct float_state *floats)
{
    __asm__ volatile("fnsave %0" : "=m"(*floats));
}

void machine_use_floats(const struct float_state *floats)
{
    __asm__ volatile("frstor %0" : : "m"(*floats));
}

void machine_use_directory(const entry_t *directory)
{
    __asm__ volatile("movl %0, %%cr3"
                     :
                     : "r"(memory_physical(directory ? directory : boot_directory))
                     : "memory");
}

/* Every directory has the kernel's part of the memory. */
void machine_begin_directory(entry_t *directory)
{
    for (uint32_t i = DIRECTORY_COUNT; i < TABLE_COUNT; i++) {
        directory[i] = boot_directory[i];
    }
}

/* This is the only time that the kernel allows any interrupts. */
void machine_wait(void)
{
    __asm__ volatile("sti; hlt; cli" : : : "memory");
}

_Noreturn void machine_halt(void)
{
    for (;;) {
        __asm__ volatile("cli; hlt");
    }
}

/* This processor sees by itself that a program has been changed. */
void machine_sync_code(uint32_t address, uint32_t length)
{
    (void)address;
    (void)length;
}
