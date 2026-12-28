/* The procedures of window.h. Nearly all of them only ask the kernel. */
#include "keys.h"
#include "window.h"
#include "../shared/ask.h"

window_t window_open(const struct window_description *description)
{
    return ask(CALL_WINDOW_OPEN, address_of(description), 0, 0, 0);
}

int32_t window_close(window_t window)
{
    return ask(CALL_WINDOW_CLOSE, (uint32_t)window, 0, 0, 0);
}

/* The kernel reads the whole array, so a short title is copied to one of that size. */
int32_t window_set_title(window_t window, const char *title)
{
    char whole[WINDOW_TITLE_SIZE] = {0};

    for (uint32_t i = 0; i < WINDOW_TITLE_SIZE - 1 && title[i]; i++) {
        whole[i] = title[i];
    }
    return ask(CALL_WINDOW_TITLE, (uint32_t)window, address_of(whole), 0, 0);
}

int32_t window_choose(window_t window)
{
    return ask(CALL_WINDOW_CHOOSE, (uint32_t)window, 0, 0, 0);
}

int32_t window_picture(window_t window, struct window_picture *picture)
{
    return ask(CALL_WINDOW_PICTURE, (uint32_t)window, address_of(picture), 0, 0);
}

int32_t window_changed(window_t window, const struct window_area *area)
{
    static const struct window_area all = {0, 0, WINDOW_WIDEST, WINDOW_HIGHEST};

    return ask(CALL_WINDOW_CHANGED, (uint32_t)window, address_of(area ? area : &all), 0, 0);
}

int32_t window_set_colour(window_t window, uint8_t number, uint32_t colour)
{
    return ask(CALL_WINDOW_COLOUR, (uint32_t)window, number, colour, 0);
}

int32_t window_accept_size(window_t window, uint32_t width, uint32_t height)
{
    return ask(CALL_WINDOW_SIZE, (uint32_t)window, width, height, 0);
}

/* ---- Events ---- */

int32_t window_next_event(struct window_event *event)
{
    const int32_t result = ask(CALL_WINDOW_EVENT, address_of(event), 0, 0, 0);

    if (result == 1) {
        keys_complete(event);
    }
    return result;
}

/* Something wakes the box at least 100 times in a second. */
int32_t window_wait_event(struct window_event *event, uint32_t longest)
{
    const uint32_t start = shared_page()->ticks;
    int32_t result = window_next_event(event);

    while (result == 0 && shared_page()->ticks - start < longest) {
        (void)ask(CALL_WAIT, 0, 0, 0, 0);
        result = window_next_event(event);
    }
    return result;
}
