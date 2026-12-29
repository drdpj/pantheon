/* Windows for native programs that were compiled in Panos: the procedures in panos/window.h. They
   are found by their names when a program starts, as those of the C library are.

   A program's windows close when it ends, however that comes about: native_run.c sees to that. */
#include "box.h"
#include "../../decompile/hardware/hardware.h"
#include "../../decompile/native/run.h"
#include "../../decompile/panos/panos.h"
#include "../windows/draw.h"

/* The name that the port's own has: build.py says how. */
const struct library_entry *port_library_find(const char *name);

/* An event as programs have it. Early C has no good way to give a union, so everything has a name
   of its own. */
struct program_event {
    uint32_t kind;
    int32_t window;
    uint32_t ticks;
    uint32_t character, code, modifiers, is_down;
    int32_t x, y;
    uint32_t buttons;
    uint32_t width, height;
    uint32_t has_keyboard;
};

/* The windows of the program that is running: a bit for each. */
static uint32_t own_windows;

static uint32_t bit_of(uint32_t window)
{
    return window < WINDOW_MOST ? 1u << window : 0;
}

/* The arguments of these are words in a row. */
static int32_t signed_at(const uint32_t *arguments, uint32_t number)
{
    return (int32_t)arguments[number];
}

/* Gets the picture of a window. Returns false if the program has no such window. */
static bool get_picture(uint32_t window, struct window_picture *picture)
{
    return window_picture((window_t)window, picture) >= 0;
}

/* ---- Windows ---- */

/* Title, width, height, flags. */
static uint32_t call_open(const uint32_t *arguments)
{
    struct window_description description = {
        .width = arguments[1],
        .height = arguments[2],
        .format = WINDOW_COLOURED,
        .flags = arguments[3],
    };
    const char *title = AT(arguments[0]);

    for (uint32_t i = 0; i < WINDOW_TITLE_SIZE - 1 && title[i]; i++) {
        description.title[i] = title[i];
    }
    const window_t window = window_open(&description);
    if (window >= 0) {
        own_windows |= bit_of((uint32_t)window);
    }
    return (uint32_t)window;
}

static uint32_t call_close(const uint32_t *arguments)
{
    own_windows &= ~bit_of(arguments[0]);
    return (uint32_t)window_close(signed_at(arguments, 0));
}

static uint32_t call_set_title(const uint32_t *arguments)
{
    return (uint32_t)window_set_title(signed_at(arguments, 0), AT(arguments[1]));
}

static uint32_t call_choose(const uint32_t *arguments)
{
    return (uint32_t)window_choose(signed_at(arguments, 0));
}

static uint32_t call_accept_size(const uint32_t *arguments)
{
    return (uint32_t)window_accept_size(signed_at(arguments, 0), arguments[1], arguments[2]);
}

/* ---- Events ---- */

static struct program_event convert(const struct window_event *event)
{
    struct program_event result = {
        .kind = event->kind,
        .window = event->window,
        .ticks = event->ticks,
    };

    switch (event->kind) {
    case WINDOW_KEY:
        result.character = event->is.key.character;
        result.code = event->is.key.code;
        result.modifiers = event->is.key.modifiers;
        result.is_down = event->is.key.is_down;
        break;
    case WINDOW_POINTER:
        result.x = event->is.pointer.x;
        result.y = event->is.pointer.y;
        result.buttons = event->is.pointer.buttons;
        break;
    case WINDOW_SIZED:
        result.width = event->is.size.width;
        result.height = event->is.size.height;
        break;
    case WINDOW_CHOSEN:
        result.has_keyboard = event->is.chosen.has_keyboard;
        break;
    default:
        break;
    }
    return result;
}

/* A place for the event, and the longest time to wait. Panos goes on meanwhile. If Escape is
   pressed in Panos's own window, this stops waiting, and the program is ended when it goes on. */
static uint32_t call_next_event(const uint32_t *arguments)
{
    const uint32_t start = hardware_ticks();
    struct window_event event = {.kind = WINDOW_NOTHING};
    int32_t found = window_next_event(&event);

    while (found == 0 && hardware_ticks() - start < arguments[1] && box_wait() >= 0) {
        found = window_next_event(&event);
    }
    *(struct program_event *)AT(arguments[0]) = convert(&event);
    return found == 1;
}

/* ---- Drawing ---- */

/* Window, left, top, width, height, colour. */
static uint32_t call_block(const uint32_t *arguments)
{
    const struct window_area area = {
        signed_at(arguments, 1),
        signed_at(arguments, 2),
        arguments[3],
        arguments[4],
    };
    struct window_picture picture;

    if (get_picture(arguments[0], &picture)) {
        draw_block(&picture, area, arguments[5]);
    }
    return 0;
}

/* Window, x and y of both ends, thickness, colour. */
static uint32_t call_line(const uint32_t *arguments)
{
    struct window_picture picture;

    if (get_picture(arguments[0], &picture)) {
        draw_line(&picture, signed_at(arguments, 1), signed_at(arguments, 2),
                  signed_at(arguments, 3), signed_at(arguments, 4), arguments[5], arguments[6]);
    }
    return 0;
}

/* Window, left, top, text, colour. */
static uint32_t call_text(const uint32_t *arguments)
{
    struct window_picture picture;

    if (!get_picture(arguments[0], &picture)) {
        return arguments[1];
    }
    return (uint32_t)draw_text(&picture, signed_at(arguments, 1), signed_at(arguments, 2),
                               AT(arguments[3]), arguments[4]);
}

static uint32_t call_changed(const uint32_t *arguments)
{
    return (uint32_t)window_changed(signed_at(arguments, 0), 0);
}

/* ---- The picture itself ---- */

static uint32_t call_dots(const uint32_t *arguments)
{
    struct window_picture picture;

    return get_picture(arguments[0], &picture) ? ADDRESS_OF(picture.dots) : 0;
}

static uint32_t call_row(const uint32_t *arguments)
{
    struct window_picture picture;

    return get_picture(arguments[0], &picture) ? picture.row_bytes / 4 : 0;
}

static uint32_t call_width(const uint32_t *arguments)
{
    struct window_picture picture;

    return get_picture(arguments[0], &picture) ? picture.width : 0;
}

static uint32_t call_height(const uint32_t *arguments)
{
    struct window_picture picture;

    return get_picture(arguments[0], &picture) ? picture.height : 0;
}

/* ---- The time ---- */

/* Places for the hour, the minute and the second. The C library has nothing for this. */
static uint32_t call_time(const uint32_t *arguments)
{
    struct date date;

    hardware_read_date(&date);
    *(uint32_t *)AT(arguments[0]) = date.hour;
    *(uint32_t *)AT(arguments[1]) = date.minute;
    *(uint32_t *)AT(arguments[2]) = date.second;
    return 0;
}

/* ---- Finding them ---- */

#define ENTRY(name)                                                                                \
    {                                                                                              \
        "window_" #name, LIBRARY_WORD,                                                             \
        {                                                                                          \
            .word = call_##name                                                                    \
        }                                                                                          \
    }

/* build.py has the port's own procedure called something else, so that this is found first. */
const struct library_entry *library_find(const char *name)
{
    static const struct library_entry entries[] = {
        ENTRY(open),       ENTRY(close),       ENTRY(set_title), ENTRY(choose), ENTRY(block),
        ENTRY(next_event), ENTRY(accept_size), ENTRY(line),      ENTRY(text),   ENTRY(changed),
        ENTRY(dots),       ENTRY(row),         ENTRY(width),     ENTRY(height), ENTRY(time),
    };
    const struct library_entry *entry =
        library_search(entries, sizeof entries / sizeof *entries, name);

    return entry ? entry : port_library_find(name);
}

/* ---- Programs ---- */

uint32_t window_library_begin(void)
{
    const uint32_t windows_of_caller = own_windows;

    own_windows = 0;
    return windows_of_caller;
}

void window_library_end(uint32_t windows_of_caller)
{
    for (uint32_t i = 0; i < WINDOW_MOST; i++) {
        if ((own_windows & bit_of(i)) != 0) {
            (void)window_close((window_t)i);
        }
    }
    own_windows = windows_of_caller;
}
