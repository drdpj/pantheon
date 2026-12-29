/* Starts the parts of the kernel that are the same on every machine, and keeps the time. */
#include "desktop.h"

uint32_t kernel_ticks;

void kernel_tick(void)
{
    enum {
        TICKS_IN_PICTURE = 4,
        TICKS_IN_REFRESH = 2,
    };

    kernel_ticks++;
    schedule_tick();
    cache_tick();
    box_tick();
    if (kernel_ticks % TICKS_IN_PICTURE == 0) {
        picture_look();
    }
    if (kernel_ticks % TICKS_IN_REFRESH == 0) {
        screen_refresh();
    }
}

void kernel_begin(const char *options, void (*begin)(void))
{
    if (!screen_start()) {
        log_panic("no screen that this can use", 0);
    }
    begin();
    box_start_all(options);
    window_choose_box(&boxes[0]);
    schedule_go_on();
}
