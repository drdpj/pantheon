/* The parts of the port's hardware layer that its drivers for the disc and the clock use. The
   others are those drivers themselves: ata.c, date.c, serial.c and sound.c in decompile/x86/. */
#include "../kernel.h"
#include "../../../decompile/x86/pc.h"

/* The disc's driver looks at this to see whether it has waited too long. Nothing interrupts the
   kernel, so the clock doesn't go on then. But the driver reads a port each time, and that takes a
   microsecond or so. */
uint32_t hardware_ticks(void)
{
    enum {
        CALLS_IN_TICK = 10000,
    };

    static uint32_t calls;

    calls++;
    return calls / CALLS_IN_TICK;
}

/* Nothing interrupts the kernel in any case, and nothing may. */
void hardware_hold_interrupts(void)
{
}

void hardware_allow_interrupts(void)
{
}
