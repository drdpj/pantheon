/* What a box does when the kernel interrupts it, and the queue of keys. */
#include "machine.h"
#include "../../decompile/io/io_screen.h"
#include "../shared/ask.h"

enum {
    KEYBOARD_STATUS = 0x64,
    STATUS_HAS_DATA = 0x01,
};

/* The keyboard, as x86/keyboard.c sees it: its status, or the next byte that it sent. */
uint8_t inb(uint16_t port)
{
    struct shared *shared = shared_page();
    const uint32_t place = shared->key_out;

    if (port == KEYBOARD_STATUS) {
        return shared->key_in != place ? STATUS_HAS_DATA : 0;
    }
    const uint8_t code = shared->keys[place];
    shared->key_out = (place + 1) % KEY_QUEUE_SIZE;
    return code;
}

/* Does what is due for each hundredth of a second that has gone. Other boxes may have had the
   processor for several of them. After a long time, some are left out. */
static void tick(void)
{
    enum {
        MOST_AT_ONCE = 10,
    };

    static uint32_t done;
    const uint32_t now = hardware_ticks();

    io_vdu_hide_cursor(shared_page()->has_keyboard == 0);
    if (now - done > MOST_AT_ONCE) {
        done = now - MOST_AT_ONCE;
    }
    while (done != now) {
        done++;
        system_tick();
    }
}

void interrupt(struct interrupt_frame *frame, uint32_t number)
{
    if (number == INTERRUPT_TIMER) {
        tick();
    } else if (number == INTERRUPT_KEY) {
        while ((inb(KEYBOARD_STATUS) & STATUS_HAS_DATA) != 0) {
            keyboard_interrupt();
        }
    } else {
        box_exception(frame, number);
        return;
    }
    *box_place(frame) = system_after_interrupt(*box_place(frame));
}
