/* What the kernel's common files need to know about the processor of a Raspberry Pi, which runs
   AArch64 code or 32-bit code. pc/machine.h has the same for a PC. */
#ifndef MACHINE_H
#define MACHINE_H

#include "../../../decompile/pi/frame.h"

/* What boot32.S or boot64.S puts on the stack. The last of r is LR. */
struct registers {
    uintptr_t r[REGISTER_COUNT];
    uintptr_t sp;
    uintptr_t pc;
    uintptr_t flags;
};

/* Makes sure that a table's entry has been written before anything uses it. */
static inline void entry_finish(const void *entry)
{
#ifdef __aarch64__
    (void)entry;
    __asm__ volatile("dsb ishst; isb" : : : "memory");
#else
    /* The first Pi's processor reads tables from memory, past its cache. */
    __asm__ volatile("mcr p15, 0, %0, c7, c10, 1; mcr p15, 0, %1, c7, c10, 4; "
                     "mcr p15, 0, %1, c7, c5, 4"
                     :
                     : "r"(entry), "r"(0)
                     : "memory");
#endif
}

/* A box has a directory, which is a page. Its entries lead to tables, which are pages too. An entry
   of a table leads to a page of the box's memory. The kernel's part of the memory has tables of its
   own, which the processor uses whatever the box is. */
#ifdef __aarch64__

#define KERNEL_BASE 0xFFFFFFFFC0000000u

struct float_state {
    uint64_t words[66]; /* 32 registers of 16 bytes, and two that say how to work */
};

typedef uint64_t entry_t;

enum {
    DIRECTORY_SHIFT = 21, /* 2 MB for each table */
    DIRECTORY_COUNT = 512,
    TABLE_COUNT = 512,
    ENTRY_THERE = 1 << 0,
    ENTRY_TABLE_OR_PAGE = 3 << 0,
    ENTRY_CACHED = 1 << 2, /* the second kind of memory in boot64.S */
    ENTRY_FOR_BOX = 1 << 6,
    ENTRY_READ_ONLY = 1 << 7,
    ENTRY_INNER = 3 << 8, /* the four processors share it */
    ENTRY_USED = 1 << 10, /* or the processor would say so */
};

static const uint64_t ENTRY_NOT_FOR_KERNEL = 1ull << 53; /* the kernel mustn't run what is there */

static inline entry_t *directory_entry(entry_t *directory, uint32_t number)
{
    return directory + number;
}

static inline bool entry_is_writable(entry_t entry)
{
    return (entry & ENTRY_READ_ONLY) == 0;
}

static inline void entry_set_table(entry_t *entry, uint32_t physical)
{
    *entry = physical | ENTRY_TABLE_OR_PAGE;
    entry_finish(entry);
}

static inline void entry_set_page(entry_t *entry, uint32_t physical, bool is_writable)
{
    *entry = physical | (is_writable ? 0u : (uint32_t)ENTRY_READ_ONLY) | ENTRY_TABLE_OR_PAGE |
             ENTRY_CACHED | ENTRY_FOR_BOX | ENTRY_INNER | ENTRY_USED | ENTRY_NOT_FOR_KERNEL;
    entry_finish(entry);
}

#else

#define KERNEL_BASE 0xC0000000u

struct float_state {
    uint64_t words[17]; /* 16 registers, and one that says how to work */
};

typedef uint32_t entry_t;

/* The processor's own tables are for 1 MB each, and four of them are in a page. So the directory
   has four entries for each of our tables. */
enum {
    DIRECTORY_SHIFT = 22,
    DIRECTORY_COUNT = 256,
    TABLE_COUNT = 1024,
    TABLES_IN_PAGE = 4,
    TABLE_SIZE = PAGE_SIZE / TABLES_IN_PAGE,
    CACHE_LINE = 32,
    ENTRY_THERE = 3 << 0,
    ENTRY_TABLE = 1 << 0,
    ENTRY_PAGE = 1 << 1,
    ENTRY_CACHED = 0x4C,
    ENTRY_CAN_WRITE = 3 << 4,
    ENTRY_CAN_READ = 1 << 9 | 2 << 4,
};

static inline entry_t *directory_entry(entry_t *directory, uint32_t number)
{
    return directory + ((uintptr_t)number * TABLES_IN_PAGE);
}

static inline bool entry_is_writable(entry_t entry)
{
    return (entry & (1u << 9)) == 0;
}

/* The page may be in the cache, with zeros that the processor wouldn't find. */
static inline void entry_set_table(entry_t *entry, uint32_t physical)
{
    for (uint32_t i = 0; i < PAGE_SIZE; i += CACHE_LINE) {
        entry_finish((const void *)(uintptr_t)(KERNEL_BASE + physical + i));
    }
    for (uint32_t i = 0; i < TABLES_IN_PAGE; i++) {
        entry[i] = (physical + (i * TABLE_SIZE)) | ENTRY_TABLE;
    }
    entry_finish(entry);
}

static inline void entry_set_page(entry_t *entry, uint32_t physical, bool is_writable)
{
    *entry = physical | ENTRY_PAGE | ENTRY_CACHED |
             (is_writable ? (uint32_t)ENTRY_CAN_WRITE : (uint32_t)ENTRY_CAN_READ);
    entry_finish(entry);
}

#endif

static inline bool entry_is_there(entry_t entry)
{
    return (entry & ENTRY_THERE) != 0;
}

/* All its addresses have 32 bits. */
static inline uint32_t entry_physical(entry_t entry)
{
    return (uint32_t)entry & ~(uint32_t)(PAGE_SIZE - 1);
}

static inline void entry_clear(entry_t *entry)
{
    *entry = 0;
    entry_finish(entry);
}

/* ---- boot32.S or boot64.S ---- */

void boot_keep_floats(struct float_state *floats);
void boot_use_floats(const struct float_state *floats);

/* ---- tables.c: the kernel's own memory ---- */

/* The kernel can reach all of the memory from KERNEL_BASE up, and these are above it. */
#define REGISTERS_BASE (KERNEL_BASE + 0x20000000u)
#define SCREEN_BASE    (KERNEL_BASE + 0x30000000u)

enum tables_kind {
    TABLES_REGISTERS,  /* each read and write happens once, and in order */
    TABLES_CACHED,     /* ordinary memory */
    TABLES_NOT_CACHED, /* memory that other chips use too */
};

enum {
    TABLES_BLOCK = 0x200000, /* memory is given out in pieces of this size */
};

extern entry_t tables_none[]; /* the directory for no box */

/* Has some physical memory appear at an address of the kernel's. The numbers are of whole
   blocks. */
void tables_map(uintptr_t address, uint32_t physical, uint32_t size, enum tables_kind kind);
/* The processor uses a directory from now on, by its physical address. */
void tables_use(uint32_t physical);

/* ---- interrupts.c ---- */

void interrupts_begin(void);
/* Deals with whatever has interrupted the processor. */
void interrupts_take(void);

/* ---- keyboard.c and pointing.c: what is plugged into USB ---- */

struct usb_input;

void keys_begin(struct usb_input *input);
/* Asks for the keys that are down now. */
void keys_tick(void);
void pointing_begin(struct usb_input *input);
void pointing_tick(void);

/* ---- layout.c: how a mouse lays out its reports ---- */

/* A number in a report. */
struct layout_field {
    uint32_t first_bit;
    uint32_t bits; /* 0 if there is no such number */
    int32_t least;
    int32_t most;
    bool is_place; /* and not how far it has moved */
};

struct layout {
    uint32_t report; /* the number that the right reports begin with, or 0 if they have none */
    struct layout_field x;
    struct layout_field y;
    struct layout_field buttons; /* a bit for each */
};

/* Reads the device's own description. Returns false if it isn't something to point with. */
bool layout_read(struct layout *layout, const uint8_t *description, uint32_t length);
int32_t layout_number(const struct layout_field *field, const uint8_t *report, uint32_t length);

#endif
