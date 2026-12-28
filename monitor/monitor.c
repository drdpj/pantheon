/* A program for a box that has nothing to do with Panos. It shows what each box is doing: whether
   it is running, how much of the processor it has, and how much memory. It is also an example of
   how little such a program needs. */
#include "draw.h"
#include "../shared/ask.h"

_Noreturn void monitor_main(void); /* NOLINT(misc-use-internal-linkage) */

enum {
    MARGIN = 16,
    ROW_HEIGHT = 96,
    FIRST_ROW = 80,
    GRAPH_LEFT = 256,
    GRAPH_WIDTH = 360,
    GRAPH_HEIGHT = 64,
    HISTORY = GRAPH_WIDTH / 6, /* seconds */
    BAR_WIDTH = 5,
    KILOBYTES_IN_PAGE = 4,
    TICKS_IN_SECOND = 100,
};

/* How much of the processor each box had in each of the last seconds, the newest last. */
static uint8_t history[MOST_BOXES][HISTORY];

static void remember(uint32_t number, uint32_t used)
{
    for (uint32_t i = 1; i < HISTORY; i++) {
        history[number][i - 1] = history[number][i];
    }
    history[number][HISTORY - 1] = (uint8_t)(used < TICKS_IN_SECOND ? used : TICKS_IN_SECOND);
}

static void draw_graph(uint32_t number, uint32_t top)
{
    draw_block(GRAPH_LEFT, top, GRAPH_WIDTH, GRAPH_HEIGHT, COLOUR_PANEL);
    for (uint32_t i = 0; i < HISTORY; i++) {
        const uint32_t height = history[number][i] * (uint32_t)GRAPH_HEIGHT / TICKS_IN_SECOND;

        draw_block(GRAPH_LEFT + (i * (GRAPH_WIDTH / HISTORY)), top + GRAPH_HEIGHT - height,
                   BAR_WIDTH, height, (uint8_t)(COLOUR_FIRST_BOX + number));
    }
}

static const char *describe(const struct box_report *report)
{
    if (report->state == BOX_STOPPED) {
        return "stopped";
    }
    return report->used > TICKS_IN_SECOND / 10 ? "busy" : "waiting";
}

static void draw_box(uint32_t number, const struct box_report *report)
{
    const uint32_t top = FIRST_ROW + (number * ROW_HEIGHT);
    const uint32_t kilobytes = report->pages * KILOBYTES_IN_PAGE;

    draw_block(0, top, GRAPH_LEFT, GRAPH_HEIGHT, COLOUR_PAPER);
    draw_text(MARGIN, top, report->name, (uint8_t)(COLOUR_FIRST_BOX + number));
    draw_text(MARGIN + 96, top, describe(report), COLOUR_INK);
    draw_number(MARGIN, top + 24, report->used, "% of the processor");
    draw_number(MARGIN, top + 48, kilobytes, " KB of memory");
    draw_graph(number, top);
}

/* start.S calls this. */
void monitor_main(void)
{
    static struct box_report reports[MOST_BOXES];
    uint32_t second = 0;

    draw_start();
    draw_text(MARGIN, 16, "Pantheon", COLOUR_INK);
    draw_text(MARGIN, 40, "F11: next box   F12: whole screen   Alt+K: stop a box", COLOUR_INK);
    for (;;) {
        const uint32_t now = shared_page()->ticks / TICKS_IN_SECOND;

        if (now != second && ask(CALL_LIST, address_of(reports), 0, 0, 0) >= 0) {
            second = now;
            for (uint32_t i = 0; i < MOST_BOXES; i++) {
                remember(i, reports[i].used);
                draw_box(i, &reports[i]);
            }
        }
        (void)ask(CALL_WAIT, 0, 0, 0, 0);
    }
}
