/* What the kernel's common files need to know about an x86 processor. pi/machine.h has the same for
   a Raspberry Pi. */
#ifndef MACHINE_H
#define MACHINE_H

/* All the PC's memory, up to MOST_MEMORY, can be reached from KERNEL_BASE up. */
#define KERNEL_BASE 0xC0000000u
#define SCREEN_BASE 0xF0000000u /* the video chip's memory */

/* What the processor and boot.S put on the stack. The last two are only there if a box was going
   on, and not the kernel. */
struct registers {
    uint32_t edi, esi, ebp, unused, ebx, edx, ecx, eax;
    uint32_t number;
    uint32_t error;
    uint32_t eip, cs, eflags;
    uint32_t esp, ss;
};

/* The x87's registers, as FNSAVE leaves them. */
struct float_state {
    uint32_t words[27];
};

/* ---- The tables that say where a box's memory is ---- */

/* A box has a directory, which is a page. Each of its entries leads to a table, which is a page
   too. An entry of that leads to a page of the box's memory. */
typedef uint32_t entry_t;

enum {
    DIRECTORY_SHIFT = 22,                       /* 4 MB for each table */
    DIRECTORY_COUNT = KERNEL_BASE >> 22,        /* the rest are for the kernel */
    TABLE_COUNT = PAGE_SIZE / sizeof(uint32_t), /* entries */
    ENTRY_THERE = 1,
    ENTRY_WRITABLE = 2,
    ENTRY_FOR_BOX = 4,
};

/* The entry for a table by its number. */
static inline entry_t *directory_entry(entry_t *directory, uint32_t number)
{
    return directory + number;
}

static inline bool entry_is_there(entry_t entry)
{
    return (entry & ENTRY_THERE) != 0;
}

static inline bool entry_is_writable(entry_t entry)
{
    return (entry & ENTRY_WRITABLE) != 0;
}

static inline uint32_t entry_physical(entry_t entry)
{
    return entry & ~(uint32_t)(PAGE_SIZE - 1);
}

static inline void entry_set_page(entry_t *entry, uint32_t physical, bool is_writable)
{
    *entry = physical | ENTRY_THERE | ENTRY_FOR_BOX | (is_writable ? ENTRY_WRITABLE : 0u);
}

static inline void entry_set_table(entry_t *entry, uint32_t physical)
{
    entry_set_page(entry, physical, true);
}

static inline void entry_clear(entry_t *entry)
{
    *entry = 0;
}

/* ---- boot.S ---- */

void boot_load_tables(void);
extern uint32_t boot_directory[]; /* the kernel's own page directory */
extern const uint32_t boot_entries[];

/* ---- keyboard.c: the controller that the keyboard and mouse are on ---- */

void keyboard_begin(void);
/* Sends a byte to the mouse, and returns its answer. */
uint8_t keyboard_ask_mouse(uint8_t byte);
/* Takes all that has arrived, from either of them. */
void keyboard_interrupt_happened(void);

/* ---- mouse.c ---- */

/* The keyboard's controller must be ready. */
void mouse_start(void);
/* The mouse has sent a byte. */
void mouse_byte(uint8_t byte);

/* ---- interrupts.c ---- */

void interrupts_begin(void);

/* ---- start.c ---- */

/* Makes the video chip's memory appear at SCREEN_BASE. */
void start_map_screen(uint32_t physical);

#endif
