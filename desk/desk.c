/* The desk: a dock at the right of the screen, with a tile for each program. A click shows the
   program's window, or starts it if there is none. If one of them is in front already, the next
   comes. The right button always starts another. At the bottom is a clock.

   This is an ordinary program, but for WINDOW_IS_DOCK and CALL_DESK_SHOW, which only it may use. So
   another desk could take its place. */
#include "../shared/ask.h"
#include "icons.h"

_Noreturn void desk_main(void); /* NOLINT(misc-use-internal-linkage) */

enum {
    TILE = 64,
    FACE = 0x2A3650,
    LIGHT = 0x5A6C8C,
    DARK = 0x0C1018,
    HELD = 0x445068,
    INK = 0xC8D0E0,
    LAMP = 0xFFC040, /* is it running? */
    ICON_LEFT = (TILE - ICON_SIZE) / 2,
    ICON_TOP = 4,
    LABEL_TOP = 46,
    CHARACTER = 8,
    TICKS_BETWEEN = 25,
};

struct tile {
    const char *name; /* or null for the one at the top, which does nothing. For PROGRAM_RUN
                         the kernel gives the box this name too */
    icon_t draw;
    enum box_program program;
    const char *command;
};

static const struct tile tiles[] = {
    {0, icon_temple, PROGRAM_COUNT, ""},
    {"Panos", icon_prompt, PROGRAM_PANOS, ""},
    {"Files", icon_folder, PROGRAM_FILES, ""},
    {"Edit", icon_page, PROGRAM_RUN, "\n!edit\n"},
    {"Paint", icon_brush, PROGRAM_RUN, "\npc:paint\n"},
    {"Monitor", icon_graph, PROGRAM_MONITOR, ""},
};

enum {
    TILE_COUNT = sizeof tiles / sizeof *tiles,
    CLOCK = TILE_COUNT, /* after the others */
    HEIGHT = (TILE_COUNT + 1) * TILE,
};

static window_t window;
static struct window_picture picture;
static uint32_t held = UINT32_MAX; /* the tile that a button went down on, or none */
static bool is_running[TILE_COUNT];

/* ---- Drawing ---- */

static uint32_t length_of(const char *text)
{
    uint32_t length = 0;

    while (text[length]) {
        length++;
    }
    return length;
}

static void draw_label(const char *text, int32_t top)
{
    const int32_t left = (TILE - ((int32_t)length_of(text) * CHARACTER)) / 2;

    (void)draw_text(&picture, left, top, text, INK);
}

/* The edges look as if the light came from the top left. A tile that is held looks pushed in. */
static void draw_face(uint32_t number)
{
    const int32_t top = (int32_t)number * TILE;
    const bool is_held = number == held;
    const struct window_area face = {0, top, TILE, TILE};
    const struct window_area up = {0, top, TILE, 1};
    const struct window_area left = {0, top, 1, TILE};
    const struct window_area down = {0, top + TILE - 1, TILE, 1};
    const struct window_area right = {TILE - 1, top, 1, TILE};

    draw_block(&picture, face, is_held ? HELD : FACE);
    draw_block(&picture, up, is_held ? DARK : LIGHT);
    draw_block(&picture, left, is_held ? DARK : LIGHT);
    draw_block(&picture, down, is_held ? LIGHT : DARK);
    draw_block(&picture, right, is_held ? LIGHT : DARK);
}

static void draw_tile(uint32_t number)
{
    const struct tile *tile = &tiles[number];
    const int32_t top = (int32_t)number * TILE;
    const struct window_area lamp = {TILE - 9, top + 5, 4, 4};
    const struct window_area all = {0, top, TILE, TILE};

    draw_face(number);
    tile->draw(&picture, ICON_LEFT, top + (tile->name ? ICON_TOP : (TILE - ICON_SIZE) / 2));
    if (tile->name) {
        draw_label(tile->name, top + LABEL_TOP);
    }
    if (is_running[number]) {
        draw_block(&picture, lamp, LAMP);
    }
    (void)window_changed(window, &all);
}

static void put_two(char *to, uint32_t number)
{
    to[0] = (char)('0' + (number / 10 % 10));
    to[1] = (char)('0' + (number % 10));
}

/* A Raspberry Pi doesn't know the time, and says that it is the year 0. */
static void draw_clock(void)
{
    static const char months[][4] = {
        "Jan", "Feb", "Mar", "Apr", "May", "Jun", "Jul", "Aug", "Sep", "Oct", "Nov", "Dec",
    };
    static uint32_t shown = UINT32_MAX;
    const int32_t top = CLOCK * TILE;
    const struct window_area all = {0, top, TILE, TILE};
    struct calls_date now = {0};
    char time[] = "00:00";
    char day[] = "00 xxx";

    (void)ask(CALL_DATE, address_of(&now), 0, 0, 0);
    if (now.minute + (now.hour * 60) == shown) {
        return;
    }
    shown = now.minute + (now.hour * 60);
    draw_face(CLOCK);
    if (now.year != 0 && now.month >= 1 && now.month <= 12) {
        put_two(time, now.hour);
        put_two(time + 3, now.minute);
        put_two(day, now.day);
        for (uint32_t i = 0; i < 3; i++) {
            day[3 + i] = months[now.month - 1][i];
        }
        draw_label(time, top + 14);
        draw_label(day, top + 34);
    } else {
        draw_label("no", top + 14);
        draw_label("clock", top + 34);
    }
    (void)window_changed(window, &all);
}

/* ---- What it does ---- */

static void start(const struct tile *tile)
{
    (void)ask(CALL_BOX_START, tile->program, address_of(tile->command), length_of(tile->command),
              0);
}

static void click(uint32_t number, bool wants_new)
{
    const struct tile *tile = &tiles[number];

    if (!tile->name) {
        return;
    }
    if (wants_new ||
        ask(CALL_DESK_SHOW, tile->program, address_of(tile->name), length_of(tile->name), 0) != 1) {
        start(tile);
    }
}

/* A click counts when the button is let go, and only if that is on the same tile. */
static void point(int32_t x, int32_t y, uint32_t buttons)
{
    static uint32_t before;
    const bool is_inside = x >= 0 && x < TILE && y >= 0 && y < TILE_COUNT * TILE;
    const uint32_t number = is_inside ? (uint32_t)y / TILE : UINT32_MAX;
    const uint32_t old = held;

    if (before == 0 && buttons != 0 && is_inside) {
        held = number;
        draw_tile(number);
    } else if (buttons == 0 && old != UINT32_MAX) {
        held = UINT32_MAX;
        draw_tile(old);
        if (number == old) {
            click(number, (before & WINDOW_RIGHT) != 0);
        }
    }
    before = buttons;
}

/* Is this what a box is running? Those that Panos runs only differ in their names. */
static bool is_for(const struct tile *tile, const struct box_report *report)
{
    if (report->state == BOX_FREE || report->state == BOX_STOPPED ||
        report->program != (uint32_t)tile->program) {
        return false;
    }
    for (uint32_t i = 0; tile->program == PROGRAM_RUN; i++) {
        if (tile->name[i] != report->name[i]) {
            return false;
        }
        if (tile->name[i] == 0) {
            break;
        }
    }
    return true;
}

/* Lights the lamps of the programs that are running. */
static void look(void)
{
    static struct box_report reports[MOST_BOXES];

    (void)ask(CALL_LIST, address_of(reports), 0, 0, 0);
    for (uint32_t i = 0; i < TILE_COUNT; i++) {
        bool is_now = false;

        for (uint32_t box = 0; box < MOST_BOXES; box++) {
            is_now |= is_for(&tiles[i], &reports[box]);
        }
        if (is_now != is_running[i]) {
            is_running[i] = is_now;
            draw_tile(i);
        }
    }
}

/* start.S calls this. */
void desk_main(void)
{
    static const struct window_description description = {
        .title = "Desk",
        .width = TILE,
        .height = HEIGHT,
        .format = WINDOW_COLOURED,
        .flags = WINDOW_IS_DOCK,
    };
    struct window_event event;

    window = window_open(&description);
    (void)window_picture(window, &picture);
    for (uint32_t i = 0; i < TILE_COUNT; i++) {
        draw_tile(i);
    }
    for (;;) {
        look();
        draw_clock();
        while (window_wait_event(&event, TICKS_BETWEEN) == 1) {
            if (event.kind == WINDOW_POINTER) {
                point(event.is.pointer.x, event.is.pointer.y, event.is.pointer.buttons);
            }
        }
    }
}
