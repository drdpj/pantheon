/* Shows what each box is doing: whether it is running, how much of the processor it has, and how
   much memory. It has nothing to do with Panos, and is an example of a program that has a window
   and only draws in it. */
#include "../shared/ask.h"
#include "../windows/draw.h"

_Noreturn void monitor_main(void); /* NOLINT(misc-use-internal-linkage) */

enum {
    WIDTH = 520,
    MARGIN = 12,
    ROW_HEIGHT = 50,
    LINE = 20,
    STATE_LEFT = 100,
    GRAPH_LEFT = 220,
    BAR_STEP = 6,
    BAR_WIDTH = 5,
    HISTORY = 48, /* seconds */
    GRAPH_WIDTH = HISTORY * BAR_STEP,
    GRAPH_HEIGHT = 38,
    KILOBYTES_IN_PAGE = 4,
    TICKS_IN_SECOND = 100,
    PAPER = 0x101828,
    PANEL = 0x202C44,
    INK = 0xE8E8F0,
};

static const uint32_t box_colours[] = {
    0xFFB040, 0x60D080, 0x60B0FF, 0xE080D0, 0xE0E060, 0xF08060, 0x60D8D8, 0xA0A8C0,
};

enum {
    COLOUR_NUMBER = sizeof box_colours / sizeof *box_colours,
    MOST_ROWS = 18, /* that fit on the screen */
};

/* How much of the processor each box had in each of the last seconds, the newest last. */
static uint8_t history[MOST_BOXES][HISTORY];
static struct window_picture picture;

static void remember(uint32_t number, uint32_t used)
{
    for (uint32_t i = 1; i < HISTORY; i++) {
        history[number][i - 1] = history[number][i];
    }
    history[number][HISTORY - 1] = (uint8_t)(used < TICKS_IN_SECOND ? used : TICKS_IN_SECOND);
}

static void draw_graph(uint32_t number, int32_t top)
{
    const struct window_area all = {GRAPH_LEFT, top, GRAPH_WIDTH, GRAPH_HEIGHT};

    draw_block(&picture, all, PANEL);
    for (int32_t i = 0; i < HISTORY; i++) {
        const uint32_t height = history[number][i] * (uint32_t)GRAPH_HEIGHT / TICKS_IN_SECOND;
        const struct window_area bar = {
            GRAPH_LEFT + (i * BAR_STEP),
            top + GRAPH_HEIGHT - (int32_t)height,
            BAR_WIDTH,
            height,
        };

        draw_block(&picture, bar, box_colours[number % COLOUR_NUMBER]);
    }
}

static const char *describe(const struct box_report *report)
{
    if (report->state == BOX_STOPPED) {
        return "stopped";
    }
    return report->used > TICKS_IN_SECOND / 10 ? "busy" : "waiting";
}

static void draw_box(uint32_t number, uint32_t row, const struct box_report *report)
{
    const int32_t top = MARGIN + ((int32_t)row * ROW_HEIGHT);
    int32_t next;

    (void)draw_text(&picture, MARGIN, top, report->name, box_colours[number % COLOUR_NUMBER]);
    (void)draw_text(&picture, STATE_LEFT, top, describe(report), INK);
    next = draw_number(&picture, MARGIN, top + LINE, report->used, INK);
    next = draw_text(&picture, next, top + LINE, "%, and ", INK);
    next = draw_number(&picture, next, top + LINE, report->pages * KILOBYTES_IN_PAGE, INK);
    (void)draw_text(&picture, next, top + LINE, " KB", INK);
    draw_graph(number, top);
}

static uint32_t height_for(uint32_t rows)
{
    return MARGIN + (rows * ROW_HEIGHT);
}

/* The window is only as high as the boxes that there are need. */
static void draw_all(window_t window)
{
    static struct box_report reports[MOST_BOXES];
    uint32_t rows = 0;

    (void)ask(CALL_LIST, address_of(reports), 0, 0, 0);
    for (uint32_t i = 0; i < MOST_BOXES; i++) {
        rows += reports[i].state != BOX_FREE;
    }
    rows = rows < MOST_ROWS ? rows : MOST_ROWS;
    if (picture.height != height_for(rows)) {
        (void)window_accept_size(window, WIDTH, height_for(rows));
        (void)window_picture(window, &picture);
    }
    const struct window_area all = {0, 0, WIDTH, picture.height};
    draw_block(&picture, all, PAPER);
    rows = 0;
    for (uint32_t i = 0; i < MOST_BOXES; i++) {
        remember(i, reports[i].used);
        if (reports[i].state != BOX_FREE && rows < MOST_ROWS) {
            draw_box(i, rows, &reports[i]);
            rows++;
        }
    }
    (void)window_changed(window, 0);
}

/* start.S calls this. */
void monitor_main(void)
{
    static const struct window_description description = {
        .title = "Monitor",
        .width = WIDTH,
        .height = MARGIN + (2 * ROW_HEIGHT), /* the desk is always there too */
        .format = WINDOW_COLOURED,
        .flags = WINDOW_CAN_CLOSE,
    };
    const window_t window = window_open(&description);
    struct window_event event;
    uint32_t second = 0;

    (void)window_picture(window, &picture);
    for (;;) {
        const uint32_t now = shared_page()->ticks / TICKS_IN_SECOND;

        if (now != second) {
            second = now;
            draw_all(window);
        }
        if (window_wait_event(&event, 10) == 1 && event.kind == WINDOW_CLOSING) {
            (void)ask(CALL_STOP, 0, 0, 0, 0);
        }
    }
}
