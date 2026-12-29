/* The file browser: a window with what is in one directory. A double click, or Return, opens
   something: a directory is shown here, a program runs in a new box with Panos, and a text goes to
   Acorn's Edit in one. */
#include "files.h"
#include "../../decompile/disc/filing.h"
#include "../../decompile/panos/panos.h"
#include "../shared/ask.h"

enum {
    WIDTH = 580,
    HEIGHT = 440,
    DOUBLE_CLICK = 40, /* ticks */
    LOOK_AGAIN = 200,
};

/* The keys that have no character. The first are those of a PC, with 16_80 for the grey ones. */
enum {
    KEY_ESCAPE = 0x01,
    KEY_BACKSPACE = 0x0E,
    KEY_ENTER = 0x1C,
    KEY_F5 = 0x3F,
    KEY_UP = 0xC8,
    KEY_PAGE_UP = 0xC9,
    KEY_DOWN = 0xD0,
    KEY_PAGE_DOWN = 0xD1,
    KEY_DELETE = 0xD3,
};

/* ---- Keys ---- */

/* A name is being typed. */
static void edit_name(uint32_t code, uint32_t character)
{
    const uint32_t length = String_LengthS(files.typed);

    if (code == KEY_ENTER) {
        files_finish();
    } else if (code == KEY_ESCAPE) {
        files.mode = FILES_BROWSING;
    } else if (files.mode == FILES_DELETING) {
        return;
    } else if (code == KEY_BACKSPACE && length != 0) {
        files.typed[length - 1] = 0;
    } else if (character > ' ' && character < 127 && length < FILES_NAME - 1) {
        files.typed[length] = (char)character;
        files.typed[length + 1] = 0;
    }
}

/* Chooses another item, some way from the one that is chosen. */
static void step(int32_t by)
{
    const int32_t last = (int32_t)files.count - 1;
    int32_t item = files.chosen < files.count ? (int32_t)files.chosen + by : 0;

    item = item < last ? item : last;
    if (last >= 0) {
        files_choose((uint32_t)(item > 0 ? item : 0));
    }
}

/* Chooses the next item whose name begins with a letter. */
static void find_letter(uint32_t character)
{
    const uint32_t start = files.chosen < files.count ? files.chosen + 1 : 0;

    for (uint32_t i = 0; i < files.count && character > ' ' && character < 127; i++) {
        const uint32_t item = (start + i) % files.count;

        if (bytes_capital(files.items[item].name[0]) == bytes_capital((char)character)) {
            files_choose(item);
            return;
        }
    }
}

static void press_key(uint32_t code, uint32_t character)
{
    if (files.mode != FILES_BROWSING) {
        edit_name(code, character);
        return;
    }
    files.message[0] = 0;
    switch (code) {
    case KEY_ENTER:
        files_open();
        break;
    case KEY_BACKSPACE:
        files_go_up();
        break;
    case KEY_F5:
        files_read();
        break;
    case KEY_DELETE:
        files_press(FILES_DELETE);
        break;
    case KEY_UP:
        step(-1);
        break;
    case KEY_DOWN:
        step(1);
        break;
    case KEY_PAGE_UP:
        step(-(int32_t)files_rows());
        break;
    case KEY_PAGE_DOWN:
        step((int32_t)files_rows());
        break;
    default:
        find_letter(character);
        break;
    }
}

/* ---- The pointer ---- */

static void click(int32_t x, int32_t y, uint32_t ticks)
{
    static uint32_t last_ticks;
    static uint32_t last_item = FILES_MOST;
    enum files_button button;
    uint32_t item;

    if (files_button_at(x, y, &button)) {
        files_press(button);
        return;
    }
    files.mode = FILES_BROWSING;
    files.message[0] = 0;
    if (!files_item_at(x, y, &item)) {
        files_choose(FILES_MOST);
        return;
    }
    files_choose(item);
    if (item == last_item && ticks - last_ticks < DOUBLE_CLICK) {
        last_item = FILES_MOST;
        files_open();
        return;
    }
    last_item = item;
    last_ticks = ticks;
}

/* Returns whether anything looks different. */
static bool point(const struct window_event *event)
{
    static uint32_t before;
    static bool is_on_bar;
    const int32_t x = event->is.pointer.x;
    const int32_t y = event->is.pointer.y;
    const uint32_t now = event->is.pointer.buttons;
    const bool is_new = before == 0 && now != 0;
    uint32_t first = files.first;

    before = now;
    if (is_new) {
        is_on_bar = files_bar_at(x, y, &first);
    }
    if (now != 0 && is_on_bar) {
        (void)files_bar_at(x, y, &first);
        files.first = first;
        return true;
    }
    if (is_new) {
        click(x, y, event->ticks);
    }
    return is_new;
}

/* ---- The window ---- */

/* Does what an event says. Returns whether the window must be drawn again. */
static bool obey(const struct window_event *event)
{
    switch (event->kind) {
    case WINDOW_KEY:
        if (event->is.key.is_down != 0) {
            press_key(event->is.key.code, event->is.key.character);
        }
        return event->is.key.is_down != 0;
    case WINDOW_POINTER:
        return point(event);
    case WINDOW_CHOSEN: /* another program may have changed something */
        if (event->is.chosen.has_keyboard != 0) {
            files_read();
        }
        return true;
    case WINDOW_SIZED:
        (void)window_accept_size(files.window, event->is.size.width, event->is.size.height);
        (void)window_picture(files.window, &files.picture);
        return true;
    case WINDOW_CLOSING:
        (void)ask(CALL_STOP, 0, 0, 0, 0);
        return false;
    default:
        return false;
    }
}

_Noreturn void files_run(void)
{
    static const struct window_description description = {
        .title = "Files",
        .width = WIDTH,
        .height = HEIGHT,
        .format = WINDOW_COLOURED,
        .flags = WINDOW_CAN_RESIZE | WINDOW_CAN_CLOSE,
    };
    struct window_event event;

    files.window = window_open(&description);
    (void)window_picture(files.window, &files.picture);
    files_go(shared_page()->command);
    files_draw();
    for (;;) {
        bool is_changed = false;

        /* Drawing takes longer than an event, so this deals with all of those first. */
        while (window_wait_event(&event, is_changed ? 0 : LOOK_AGAIN) == 1) {
            is_changed |= obey(&event);
        }
        if (is_changed) {
            files_draw();
        }
    }
}
