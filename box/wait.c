/* Waiting, for what isn't a keyboard. */
#include "box.h"
#include "../../decompile/hardware/hardware.h"
#include "../../decompile/io/io_keyboard.h"

result_t box_wait(void)
{
    if (io_waiting) {
        io_waiting();
    }
    if (handler_event_waiting != 0) {
        return handler_event_error;
    }
    hardware_wait();
    return 0;
}
