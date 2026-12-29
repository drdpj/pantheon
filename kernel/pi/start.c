/* Starts a Raspberry Pi. boot32.S or boot64.S has started the processor, with tables for the first
   128 MB. */
#include "../kernel.h"
#include "../../../decompile/pi/pi.h"

uintptr_t pi_registers;
uintptr_t pi_shared;

/* NOLINTNEXTLINE(misc-use-internal-linkage) */
_Noreturn void pi_main(uint32_t registers);

/* Has the chip's registers appear, and gives the drivers some memory that the other chips see as
   the processor does. That comes after the kernel. Returns where it ends. */
static uint32_t map_devices(uint32_t registers)
{
    enum {
        REGISTERS_SIZE = 0x1000000,
    };

    const uint32_t shared =
        (memory_physical(kernel_end) + TABLES_BLOCK - 1) & ~(uint32_t)(TABLES_BLOCK - 1);

    tables_map(REGISTERS_BASE, registers, REGISTERS_SIZE, TABLES_REGISTERS);
    pi_registers = REGISTERS_BASE;
    tables_map(KERNEL_BASE + shared, shared, TABLES_BLOCK, TABLES_NOT_CACHED);
    pi_shared = KERNEL_BASE + shared;
    return shared + TABLES_BLOCK;
}

/* How much memory the processor has. The graphics chip has the rest. */
static uint32_t find_memory(void)
{
    enum {
        GET_MEMORY = 0x10005,
        USUAL = 64 * 1024 * 1024,
    };

    uint32_t words[] = {0, 0}; /* where it begins, and its size */

    if (!mailbox_ask(GET_MEMORY, words, 2) || words[1] < USUAL) {
        return USUAL;
    }
    return words[1] < MOST_MEMORY ? words[1] & ~(uint32_t)(TABLES_BLOCK - 1) : MOST_MEMORY;
}

/* The boot files call this, and say where the registers are. */
void pi_main(uint32_t registers)
{
    enum {
        ALREADY_THERE = 128 * 1024 * 1024,
    };

    char options[OPTIONS_SIZE];
    const uint32_t free = map_devices(registers);

    clear_bytes(tables_none, PAGE_SIZE); /* a null pointer should be found */
    machine_begin_directory(tables_none);
    machine_use_directory(0);
    serial_start();
    const uint32_t end = find_memory();
    if (end > ALREADY_THERE) {
        tables_map(KERNEL_BASE + ALREADY_THERE, ALREADY_THERE, end - ALREADY_THERE, TABLES_CACHED);
    }
    memory_begin(memory_physical(kernel_end), free - TABLES_BLOCK);
    memory_begin(free, end);
    mailbox_get_options(options, sizeof options);
    kernel_begin(options, interrupts_begin);
}
