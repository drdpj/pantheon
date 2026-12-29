/* Joins the port's drivers for the Pi, in decompile/pi, to the kernel. The others that are used are
   card.c, mailbox.c, pins.c, serial.c, sound.c, timer.c and the ones for USB. */
#include "../kernel.h"
#include "../../../decompile/pi/pi.h"
#include "../../../decompile/pi/usb.h"

/* Finds what is plugged into USB, and starts the timer. */
void interrupts_begin(void)
{
    enum {
        MOST_INPUTS = 8,
    };

    static struct usb_input inputs[MOST_INPUTS];
    const uint32_t count = usb_find_inputs(inputs, MOST_INPUTS);

    for (uint32_t i = 0; i < count; i++) {
        if (inputs[i].protocol == USB_KEYBOARD) {
            keys_begin(&inputs[i]);
        } else {
            pointing_begin(&inputs[i]);
        }
    }
    timer_start();
}

/* ---- What timer.c calls, a hundred times in a second ---- */

void keyboard_tick(void)
{
    keys_tick();
    pointing_tick();
}

void system_tick(void)
{
    kernel_tick();
}

/* What arrives at the serial port isn't used, and screen.c looks after the screen. */
void serial_tick(void)
{
}

void picture_tick(void)
{
}

/* ---- Others ---- */

/* The Pi doesn't remember the date when it is off. This one makes no sense, so Panos's clock isn't
   set. */
void hardware_read_date(struct date *date)
{
    static const struct date none;

    *date = none;
}
