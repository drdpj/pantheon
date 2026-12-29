/* Waiting, for what isn't a keyboard. */
#include "box.h"
#include "../../decompile/hardware/hardware.h"
#include "../../decompile/system/programs.h"

result_t box_wait(void)
{
    programs_serve_events();
    if (handler_event_waiting != 0) {
        return handler_event_error;
    }
    hardware_wait();
    return 0;
}
