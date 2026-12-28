/* Gets the keyboard ready. The BIOS has used it, and may have stopped in the middle of something if
   a key was pressed at the wrong moment. So nothing that it did is relied on. */
#include "kernel.h"
#include "../../decompile/x86/pc.h"

enum {
    DATA = 0x60,
    STATUS = 0x64, /* and commands for the controller, when it is written */
    HAS_DATA = 0x01,
    IS_BUSY = 0x02,
    LONGEST_WAIT = 100000, /* times that a port is read, at a microsecond or so each */
};

enum {
    WRITE_SETTINGS = 0x60, /* a command. The settings follow, as data */
    SETTINGS = 0x61,       /* an interrupt for each byte, the usual codes for keys, and no mouse */
    TURN_ON = 0xAE,        /* a command, for the keyboard's own port */
    SEND_KEYS = 0xF4,      /* for the keyboard itself, which answers with a byte */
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

/* The keyboard sends nothing new until the last byte has been read. */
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
    write(STATUS, TURN_ON);
    write(DATA, SEND_KEYS);
    wait_for(HAS_DATA, true);
    empty();
}
