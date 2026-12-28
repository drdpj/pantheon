/* What happens when the processor is interrupted: by the timer, the keyboard, a box that calls the
   kernel, or something that a box did wrong. */
#include "desktop.h"
#include "../../decompile/x86/pc.h"

enum {
    ENTRY_COUNT = 129, /* up to CALL */
    MADE_COUNT = 48,   /* the entries before that which boot.S has */
    FIRST_HARDWARE_INTERRUPT = 32,
    TIMER_INTERRUPT = FIRST_HARDWARE_INTERRUPT,
    KEYBOARD_INTERRUPT = FIRST_HARDWARE_INTERRUPT + 1,
    FIRST_ON_SECOND_CONTROLLER = FIRST_HARDWARE_INTERRUPT + 8,
    MOUSE_INTERRUPT = FIRST_HARDWARE_INTERRUPT + 12,
    PAGE_FAULT = 14,
    WAS_WRITING = 2, /* in a page fault's error */
};

/* The two interrupt controllers. */
enum {
    CONTROLLER_1 = 0x20,
    CONTROLLER_1_DATA = 0x21,
    CONTROLLER_2 = 0xA0,
    CONTROLLER_2_DATA = 0xA1,
    END_OF_INTERRUPT = 0x20,
};

enum {
    TIMER_CLOCK = 1193182, /* cycles in a second */
    TIMER_CHANNEL_0 = 0x40,
    TIMER_CONTROL = 0x43,
};

/* An entry of the processor's interrupt table. */
struct gate {
    uint16_t offset_low;
    uint16_t selector;
    uint16_t type;
    uint16_t offset_high;
};

enum {
    CODE_SELECTOR = 8,
    INTERRUPT_GATE = 0x8E00,
    GATE_FOR_BOXES = 0xEE00, /* a box may use this one itself */
};

uint32_t interrupts_ticks;
static struct gate table[ENTRY_COUNT];

void interrupts_happened(struct registers *registers); /* NOLINT(misc-use-internal-linkage) */

/* ---- What happened ---- */

static void tick(void)
{
    enum {
        TICKS_IN_PICTURE = 4,
        TICKS_IN_REFRESH = 2,
    };

    interrupts_ticks++;
    schedule_tick();
    if (interrupts_ticks % TICKS_IN_PICTURE == 0) {
        picture_look();
    }
    if (interrupts_ticks % TICKS_IN_REFRESH == 0) {
        screen_refresh();
    }
}

static void hardware_interrupt(uint32_t number)
{
    if (number == TIMER_INTERRUPT) {
        tick();
    } else if (number == KEYBOARD_INTERRUPT || number == MOUSE_INTERRUPT) {
        keyboard_interrupt_happened();
    }
    if (number >= FIRST_ON_SECOND_CONTROLLER) {
        outb(CONTROLLER_2, END_OF_INTERRUPT);
    }
    outb(CONTROLLER_1, END_OF_INTERRUPT);
}

/* A box did something wrong, or touched a page that it hasn't got yet. */
static void box_exception(struct box *box, uint32_t number, uint32_t error)
{
    if (number == PAGE_FAULT) {
        uint32_t address;

        __asm__ volatile("movl %%cr2, %0" : "=r"(address));
        if (space_prepare(&box->space, address, 1, (error & WAS_WRITING) != 0)) {
            return;
        }
    }
    box_interrupt(box, number, error);
}

/* boot.S calls this for everything. If a box was going on, this doesn't return. */
void interrupts_happened(struct registers *registers)
{
    const uint32_t number = registers->number;
    const bool was_in_kernel = (registers->cs & 3) == 0;

    if (was_in_kernel) {
        if (number < FIRST_HARDWARE_INTERRUPT) {
            log_number(number);
            log_panic("exception in the kernel at", registers->eip);
        }
        hardware_interrupt(number);
        return;
    }
    box_current->registers = *registers;
    if (number == CALL) {
        calls_obey(box_current);
    } else if (number < FIRST_HARDWARE_INTERRUPT) {
        box_exception(box_current, number, registers->error);
    } else {
        hardware_interrupt(number);
    }
    schedule_go_on();
}

/* ---- Starting ---- */

static void set_gate(uint32_t number, uint32_t entry, uint16_t type)
{
    table[number].offset_low = (uint16_t)entry;
    table[number].offset_high = (uint16_t)(entry >> 16);
    table[number].selector = CODE_SELECTOR;
    table[number].type = type;
}

static void set_table(void)
{
    struct {
        uint16_t limit;
        uint32_t base;
    } __attribute__((packed)) pointer = {sizeof table - 1, (uint32_t)(uintptr_t)table};

    for (uint32_t i = 0; i < MADE_COUNT; i++) {
        set_gate(i, boot_entries[i], INTERRUPT_GATE);
    }
    set_gate(CALL, boot_entries[MADE_COUNT], GATE_FOR_BOXES);
    __asm__ volatile("lidt %0" : : "m"(pointer));
}

/* Moves the hardware interrupts away from the exceptions, and allows only those of the timer,
   the keyboard and the mouse. Each controller needs four bytes, in this order. */
static void set_controllers(void)
{
    outb(CONTROLLER_1, 0x11); /* start */
    outb(CONTROLLER_2, 0x11);
    outb(CONTROLLER_1_DATA, FIRST_HARDWARE_INTERRUPT);
    outb(CONTROLLER_2_DATA, FIRST_ON_SECOND_CONTROLLER);
    outb(CONTROLLER_1_DATA, 4); /* the second is on input 2 of the first */
    outb(CONTROLLER_2_DATA, 2);
    outb(CONTROLLER_1_DATA, 1); /* 8086 mode */
    outb(CONTROLLER_2_DATA, 1);
    outb(CONTROLLER_1_DATA, 0xF8); /* a 1 blocks an interrupt. 2 is for the other controller */
    outb(CONTROLLER_2_DATA, 0xEF);
}

static void set_timer(void)
{
    const uint16_t divisor = TIMER_CLOCK / HARDWARE_TICKS_IN_SECOND;

    outb(TIMER_CONTROL, 0x34); /* channel 0, both bytes, repeating */
    outb(TIMER_CHANNEL_0, (uint8_t)divisor);
    outb(TIMER_CHANNEL_0, (uint8_t)(divisor >> 8));
}

/* Nothing can happen until schedule.c allows it. */
void interrupts_begin(void)
{
    set_table();
    set_controllers();
    set_timer();
    keyboard_begin();
    mouse_start();
}
