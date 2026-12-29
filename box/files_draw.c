/* What the file browser's window looks like: buttons, the path, the list, and a line for messages.
 */
#include "files.h"
#include "../../decompile/panos/panos.h"

enum {
    BUTTONS_HEIGHT = 32,
    BUTTON_TOP = 5,
    BUTTON_HEIGHT = 22,
    PATH_HEIGHT = 22,
    LIST_TOP = BUTTONS_HEIGHT + PATH_HEIGHT,
    ROW = 20,
    FOOT = 24,
    BAR_WIDTH = 14,
    MARGIN = 8,
    ICON_WIDTH = 24,
    NAME_WIDTH = 176,
    LENGTH_WIDTH = 80, /* the numbers end here */
    LETTER = 8,
};

/* The colours of the windows' own frames, and some more. */
enum {
    PAPER = 0x101828,
    OTHER_PAPER = 0x141E32, /* every second row */
    PANEL = 0x2A3650,
    LIGHT = 0x5A6C8C,
    DARK = 0x0C1018,
    INK = 0xE8E8F0,
    FAINT = 0x8090A8,
    CHOSEN = 0xFFC040,
    CHOSEN_INK = 0x201800,
};

static const char *const button_names[FILES_BUTTON_COUNT] = {
    "Up", "New directory", "Rename", "Delete", "Copy", "Paste",
};

/* ---- Places ---- */

static uint32_t list_height(void)
{
    const uint32_t others = LIST_TOP + FOOT;

    return files.picture.height > others + ROW ? files.picture.height - others : (uint32_t)ROW;
}

uint32_t files_rows(void)
{
    return list_height() / ROW;
}

static struct window_area button_area(enum files_button button)
{
    struct window_area area = {MARGIN, BUTTON_TOP, 0, BUTTON_HEIGHT};

    for (uint32_t i = 0; i <= (uint32_t)button; i++) {
        area.left += (int32_t)(area.width != 0 ? area.width + 4 : 0);
        area.width = (String_LengthS(button_names[i]) + 2) * LETTER;
    }
    return area;
}

static bool is_in(const struct window_area *area, int32_t x, int32_t y)
{
    return x >= area->left && x < area->left + (int32_t)area->width && y >= area->top &&
           y < area->top + (int32_t)area->height;
}

bool files_button_at(int32_t x, int32_t y, enum files_button *button)
{
    for (uint32_t i = 0; i < FILES_BUTTON_COUNT; i++) {
        const struct window_area area = button_area((enum files_button)i);

        if (is_in(&area, x, y)) {
            *button = (enum files_button)i;
            return true;
        }
    }
    return false;
}

/* The strip at the right, which shows how much of the list is seen. */
static struct window_area bar_area(void)
{
    const struct window_area area = {
        (int32_t)files.picture.width - BAR_WIDTH,
        LIST_TOP,
        BAR_WIDTH,
        list_height(),
    };

    return area;
}

bool files_item_at(int32_t x, int32_t y, uint32_t *item)
{
    const uint32_t row = (uint32_t)(y - LIST_TOP) / ROW;

    if (y < LIST_TOP || row >= files_rows() || x < 0 || x >= bar_area().left ||
        files.first + row >= files.count) {
        return false;
    }
    *item = files.first + row;
    return true;
}

bool files_bar_at(int32_t x, int32_t y, uint32_t *first)
{
    const struct window_area bar = bar_area();
    const uint32_t rows = files_rows();

    if (!is_in(&bar, x, y) || files.count <= rows) {
        return false;
    }
    /* The middle of what is seen goes to the pointer. */
    const uint32_t item = (uint32_t)(y - bar.top) * files.count / bar.height;
    const uint32_t most = files.count - rows;
    const uint32_t wanted = item > rows / 2 ? item - (rows / 2) : 0;
    *first = wanted < most ? wanted : most;
    return true;
}

/* ---- Drawing ---- */

static void draw_buttons(void)
{
    const struct window_area panel = {0, 0, files.picture.width, LIST_TOP};

    draw_block(&files.picture, panel, PANEL);
    for (uint32_t i = 0; i < FILES_BUTTON_COUNT; i++) {
        const struct window_area area = button_area((enum files_button)i);
        const struct window_area shadow = {area.left + 1, area.top + 1, area.width, area.height};
        const struct window_area face = {
            area.left + 1,
            area.top + 1,
            area.width - 1,
            area.height - 1,
        };

        draw_block(&files.picture, shadow, DARK);
        draw_block(&files.picture, area, LIGHT);
        draw_block(&files.picture, face, PANEL);
        (void)draw_text(&files.picture, area.left + LETTER, area.top + 4, button_names[i], INK);
    }
    (void)draw_text(&files.picture, MARGIN, BUTTONS_HEIGHT + 2,
                    files.path[0] != 0 ? files.path : "Discs", CHOSEN);
}

static void draw_icon(int32_t top, enum files_kind kind)
{
    static const uint32_t colours[] = {
        [FILES_DISC] = 0x90A0B8, [FILES_DIRECTORY] = 0xF0B840, [FILES_PROGRAM] = 0x60D080,
        [FILES_TEXT] = 0xF4F0E0, [FILES_OTHER] = 0x687890,
    };
    const struct window_area flap = {MARGIN, top + 4, 7, 3};
    const struct window_area folder = {MARGIN, top + 6, 16, 10};
    const struct window_area page = {MARGIN + 2, top + 3, 11, 14};
    const struct window_area line = {MARGIN + 4, top + 7, 7, 1};
    const struct window_area lower_line = {MARGIN + 4, top + 11, 7, 1};

    if (kind == FILES_DIRECTORY) {
        draw_block(&files.picture, flap, colours[kind]);
    }
    draw_block(&files.picture, kind <= FILES_DIRECTORY ? folder : page, colours[kind]);
    if (kind > FILES_DIRECTORY) {
        draw_block(&files.picture, line, PAPER);
        draw_block(&files.picture, lower_line, PAPER);
    }
}

/* Draws a number that ends at a place. */
static void draw_length(int32_t right, int32_t top, uint32_t length, uint32_t ink)
{
    uint32_t digits = 1;

    for (uint32_t rest = length; rest >= 10; rest /= 10) {
        digits++;
    }
    (void)draw_number(&files.picture, right - ((int32_t)digits * LETTER), top, length, ink);
}

static void draw_item(uint32_t row)
{
    const uint32_t number = files.first + row;
    const struct files_item *item = &files.items[number];
    const int32_t top = LIST_TOP + ((int32_t)row * ROW);
    const struct window_area all = {0, top, files.picture.width - BAR_WIDTH, ROW};
    const bool is_chosen = number == files.chosen;
    const uint32_t ink = is_chosen ? CHOSEN_INK : INK;
    const uint32_t paper = row % 2 != 0 ? OTHER_PAPER : PAPER;
    const int32_t name_left = MARGIN + ICON_WIDTH;
    const int32_t length_right = name_left + NAME_WIDTH + LENGTH_WIDTH;

    draw_block(&files.picture, all, is_chosen ? (uint32_t)CHOSEN : paper);
    if (number >= files.count) {
        return;
    }
    draw_icon(top, item->kind);
    (void)draw_text(&files.picture, name_left, top + 2, item->name, ink);
    if (item->kind > FILES_DIRECTORY) {
        draw_length(length_right, top + 2, item->length, ink);
    }
    if (item->kind != FILES_DIRECTORY) {
        (void)draw_text(&files.picture, length_right + (3 * LETTER), top + 2, item->date,
                        is_chosen ? CHOSEN_INK : FAINT);
    }
}

static void draw_bar(void)
{
    const struct window_area bar = bar_area();
    const uint32_t rows = files_rows();
    struct window_area seen = {bar.left + 2, bar.top + 2, BAR_WIDTH - 4, bar.height - 4};

    draw_block(&files.picture, bar, DARK);
    if (files.count > rows) {
        seen.top += (int32_t)(files.first * seen.height / files.count);
        seen.height = (rows * seen.height / files.count) + 1;
        draw_block(&files.picture, seen, LIGHT);
    }
}

static void draw_foot(void)
{
    static const char *const questions[] = {
        [FILES_BROWSING] = "",
        [FILES_MAKING] = "Name for the new directory: ",
        [FILES_RENAMING] = "New name: ",
        [FILES_DELETING] = "Return deletes it, and Escape doesn't: ",
    };
    const int32_t top = (int32_t)files.picture.height - FOOT;
    const struct window_area foot = {0, top, files.picture.width, FOOT};
    int32_t next = MARGIN;

    draw_block(&files.picture, foot, PANEL);
    if (files.mode != FILES_BROWSING) {
        next = draw_text(&files.picture, next, top + 4, questions[files.mode], CHOSEN);
        next = draw_text(&files.picture, next, top + 4, files.typed, INK);
        if (files.mode != FILES_DELETING) {
            (void)draw_text(&files.picture, next, top + 4, "_", CHOSEN);
        }
    } else if (files.message[0] != 0) {
        (void)draw_text(&files.picture, next, top + 4, files.message, CHOSEN);
    } else {
        next = draw_number(&files.picture, next, top + 4, files.count, FAINT);
        (void)draw_text(&files.picture, next, top + 4,
                        files.path[0] == 0 ? " discs" : " files and directories", FAINT);
    }
}

void files_draw(void)
{
    const struct window_area rest = {
        0,
        LIST_TOP + (int32_t)(files_rows() * ROW),
        files.picture.width,
        ROW,
    };

    draw_buttons();
    draw_block(&files.picture, rest, PAPER);
    for (uint32_t row = 0; row < files_rows(); row++) {
        draw_item(row);
    }
    draw_bar();
    draw_foot();
    (void)window_changed(files.window, 0);
}
