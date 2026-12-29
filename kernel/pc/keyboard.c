/* The controller that the keyboard and the mouse are on. The BIOS has used it, and may have stopped
   in the middle of something if a key was pressed at the wrong moment. So nothing that it did is
   relied on. */
#include "../desktop.h"
#include "../../../decompile/x86/pc.h"

enum {
    DATA = 0x60,
    STATUS = 0x64, /* and commands for the controller, when it is written */
    HAS_DATA = 0x01,
    IS_BUSY = 0x02,
    FROM_MOUSE = 0x20,
    LONGEST_WAIT = 100000, /* times that a port is read, at a microsecond or so each */
    MOST_AT_ONCE = 64,
};

enum {
    WRITE_SETTINGS = 0x60, /* a command. The settings follow, as data */
    SETTINGS = 0x43,       /* interrupts for both, and the usual codes for keys */
    TURN_ON_KEYBOARD = 0xAE,
    TURN_ON_MOUSE = 0xA8,
    TO_MOUSE = 0xD4,  /* a command: the next byte is for the mouse */
    SEND_KEYS = 0xF4, /* for the keyboard itself, which answers with a byte */
};

/* Waits for a bit of the status to be on or off, but not for ever. */
static void wait_for(uint8_t bit, bool on)
{
    for (uint32_t i = 0; i < LONGEST_WAIT; i++) {
        if (((inb(STATUS) & bit) != 0) == on) {
            return;
        }
    }
}

static void write(uint16_t port, uint8_t value)
{
    wait_for(IS_BUSY, false);
    outb(port, value);
}

/* Neither sends anything new until the last byte has been read. */
static void empty(void)
{
    for (uint32_t i = 0; i < LONGEST_WAIT && (inb(STATUS) & HAS_DATA) != 0; i++) {
        (void)inb(DATA);
    }
}

void keyboard_begin(void)
{
    empty();
    write(STATUS, WRITE_SETTINGS);
    write(DATA, SETTINGS);
    write(STATUS, TURN_ON_MOUSE);
    write(STATUS, TURN_ON_KEYBOARD);
    write(DATA, SEND_KEYS);
    wait_for(HAS_DATA, true);
    empty();
}

uint8_t keyboard_ask_mouse(uint8_t byte)
{
    write(STATUS, TO_MOUSE);
    write(DATA, byte);
    wait_for(HAS_DATA, true);
    return inb(DATA);
}

/* The two have an interrupt each, but there is one place for their bytes. The status says whose
   this is. */
void keyboard_interrupt_happened(void)
{
    for (uint32_t i = 0; i < MOST_AT_ONCE; i++) {
        const uint8_t status = inb(STATUS);

        if ((status & HAS_DATA) == 0) {
            return;
        }
        const uint8_t byte = inb(DATA);
        if ((status & FROM_MOUSE) != 0) {
            mouse_byte(byte);
        } else {
            front_key(byte);
        }
    }
}
