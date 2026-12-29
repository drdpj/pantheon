/* The tables that say where the kernel's own memory is, and of what kind. boot32.S or boot64.S
   begins them. */
#include "../kernel.h"

#ifdef __aarch64__

enum {
    ENTRIES = 512, /* in a table */
    BLOCK = 0x401, /* and it has been used, or the processor would say so */
    INNER = 0x300, /* shared by the four processors */
    KIND_SHIFT = 2,
};

static const uint64_t NO_CODE = 3ull << 53;

entry_t tables_none[ENTRIES] __attribute__((aligned(PAGE_SIZE)));
/* The next ones are for boot64.S too. NOLINTBEGIN(misc-use-internal-linkage) */
entry_t tables_blocks[ENTRIES] __attribute__((aligned(PAGE_SIZE)));
entry_t tables_top[ENTRIES] __attribute__((aligned(PAGE_SIZE)));
/* NOLINTEND(misc-use-internal-linkage) */

/* The kinds have the same order as those in boot64.S. */
static void set_block(uint32_t number, uint32_t physical, enum tables_kind kind)
{
    tables_blocks[number] = physical | BLOCK | INNER | (uint32_t)kind << KIND_SHIFT |
                            (kind == TABLES_CACHED ? 0 : NO_CODE);
    entry_finish(&tables_blocks[number]);
}

static void forget(void)
{
    __asm__ volatile("dsb sy; tlbi vmalle1; dsb sy; isb" : : : "memory");
}

static void clean_line(uintptr_t address)
{
    __asm__ volatile("dc civac, %0" : : "r"(address) : "memory");
}

void tables_use(uint32_t physical)
{
    __asm__ volatile("msr ttbr0_el1, %0; isb" : : "r"((uint64_t)physical) : "memory");
    forget();
}

#else

enum {
    MEGABYTE = 0x100000,
    ENTRIES = 4096,
    ENTRIES_FOR_BOX = 1024,
    SECTION = 0x00402, /* only for the kernel */
};

entry_t tables_none[ENTRIES_FOR_BOX] __attribute__((aligned(PAGE_SIZE)));
/* This is for boot32.S too. NOLINTNEXTLINE(misc-use-internal-linkage) */
entry_t tables_sections[ENTRIES] __attribute__((aligned(16384)));

/* The processor has a table for each megabyte, so a block is two entries. */
static void set_block(uint32_t number, uint32_t physical, enum tables_kind kind)
{
    static const uint32_t bits[] = {
        [TABLES_REGISTERS] = 0x00014,
        [TABLES_CACHED] = 0x0100C,
        [TABLES_NOT_CACHED] = 0x01010,
    };

    for (uint32_t i = 0; i < TABLES_BLOCK / MEGABYTE; i++) {
        entry_t *entry = &tables_sections[(KERNEL_BASE / MEGABYTE) + (number * 2) + i];

        *entry = (physical + (i * MEGABYTE)) | SECTION | bits[kind];
        entry_finish(entry);
    }
}

/* What the processor knew of the tables, and where it thought that programs would go next. */
static void forget(void)
{
    __asm__ volatile("mcr p15, 0, %0, c7, c10, 4; mcr p15, 0, %0, c8, c7, 0; "
                     "mcr p15, 0, %0, c7, c5, 6; mcr p15, 0, %0, c7, c10, 4; "
                     "mcr p15, 0, %0, c7, c5, 4"
                     :
                     : "r"(0)
                     : "memory");
}

static void clean_line(uintptr_t address)
{
    __asm__ volatile("mcr p15, 0, %0, c7, c14, 1" : : "r"(address) : "memory");
}

void tables_use(uint32_t physical)
{
    __asm__ volatile("mcr p15, 0, %0, c7, c10, 4; mcr p15, 0, %1, c2, c0, 0; "
                     "mcr p15, 0, %0, c7, c5, 4"
                     :
                     : "r"(0), "r"(physical)
                     : "memory");
    forget();
}

#endif

/* Memory that was cached and won't be is written back first. */
void tables_map(uintptr_t address, uint32_t physical, uint32_t size, enum tables_kind kind)
{
    enum {
        CACHE_LINE_AT_LEAST = 32,
    };

    const uint32_t first = (uint32_t)(address - KERNEL_BASE) / TABLES_BLOCK;
    const bool was_cached = address < REGISTERS_BASE;

    for (uint32_t at = 0; kind == TABLES_NOT_CACHED && was_cached && at < size;
         at += CACHE_LINE_AT_LEAST) {
        clean_line(address + at);
    }
    for (uint32_t i = 0; i < size / TABLES_BLOCK; i++) {
        set_block(first + i, physical + (i * TABLES_BLOCK), kind);
    }
    forget();
}
