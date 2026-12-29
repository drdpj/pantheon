/* The keyboard. What is typed goes to the window in front. The kernel keeps a few keys for itself:

     F11             bring the window at the back to the front
     Alt with 1 to 9 bring that box to the front
     F12             give the front box's Panos screen all of the real one, or stop that
     Alt with K      stop the front box
     Return          start the front box again, if it has stopped

   A program with windows of its own gets an event for each key. A box with Panos gets the bytes
   that the keyboard sent, as a PC would. */
#include "desktop.h"

/* The codes that the keyboard sends. The top bit is set when the key is let go. */
enum {
    RELEASED = 0x80,
    EXTENDED = 0xE0, /* the next code is another key */
    KEY_1 = 0x02,
    KEY_9 = 0x0A,
    KEY_ENTER = 0x1C,
    KEY_CONTROL = 0x1D,
    KEY_K = 0x25,
    KEY_LEFT_SHIFT = 0x2A,
    KEY_RIGHT_SHIFT = 0x36,
    KEY_ALT = 0x38,
    KEY_F11 = 0x57,
    KEY_F12 = 0x58,
};

/* ---- Boxes that have a keyboard of their own ---- */

/* Puts a code in the box's queue. The box could have changed the numbers there, so they are only
   used within the queue. */
static void put(struct box *box, uint8_t code)
{
    struct shared *shared = box->shared;
    const uint32_t place = shared->key_in % KEY_QUEUE_SIZE;

    shared->keys[place] = code;
    shared->key_in = (place + 1) % KEY_QUEUE_SIZE;
    box->has_key = true;
}

/* Sends a key to a box, unless its queue is too full. A key that is pressed needs half of the queue
   to be free, and one that is let go needs only room for itself. So if a box hears that a key was
   pressed, it hears that it was let go. Otherwise Ctrl could stay down for ever. */
static void send(struct box *box, bool is_extended, uint8_t code)
{
    enum {
        LONGEST_KEY = 2, /* codes */
    };
    const struct shared *shared = box->shared;
    const uint32_t used = (shared->key_in - shared->key_out) % KEY_QUEUE_SIZE;
    const uint32_t most =
        (code & RELEASED) != 0 ? KEY_QUEUE_SIZE - 1 - LONGEST_KEY : KEY_QUEUE_SIZE / 2;

    if (used > most) {
        return;
    }
    if (is_extended) {
        put(box, EXTENDED);
    }
    put(box, code);
}

/* A program that has windows knows that it has lost the keyboard, so this is only for the others.
 */
void front_release_keys(struct box *box)
{
    if (!box->has_screen || box->state == BOX_STOPPED || box->state == BOX_FREE) {
        return;
    }
    send(box, false, KEY_LEFT_SHIFT | RELEASED);
    send(box, false, KEY_RIGHT_SHIFT | RELEASED);
    send(box, false, KEY_CONTROL | RELEASED);
    send(box, true, KEY_CONTROL | RELEASED);
}

/* ---- Keys ---- */

/* A key for a program's own window. The program works out which character it is. */
static void tell(const struct window *window, bool is_extended, uint8_t code)
{
    const bool is_down = (code & RELEASED) == 0;
    const uint32_t key = (code & ~(uint32_t)RELEASED) | (is_extended ? RELEASED : 0u);
    const struct window_event event = {
        .kind = WINDOW_KEY,
        .is.key = {.code = key, .is_down = is_down},
    };

    events_add(window, event, !is_down);
}

/* Does what a key of the kernel's own is for. Returns false if it is any other. */
static bool obey_key(uint8_t key, bool alt_is_down)
{
    const struct window *window = window_in_front();
    struct box *box = window ? window->box : 0;

    if (key == KEY_F11) {
        window_choose_next();
    } else if (key == KEY_F12) {
        screen_change_view();
    } else if (alt_is_down && key >= KEY_1 && key <= KEY_9) {
        window_choose_box(&boxes[key - KEY_1]);
    } else if (alt_is_down && key == KEY_K && box) {
        if (box->state != BOX_STOPPED) {
            box_stop(box, STOPPED_BY_USER);
        }
    } else if (box && box->state == BOX_STOPPED && key == KEY_ENTER) {
        box_start(box);
    } else {
        return !box || box->state == BOX_STOPPED;
    }
    return true;
}

void front_key(uint8_t code)
{
    static bool alt_is_down;
    static bool after_extended;
    const bool is_extended = after_extended;

    after_extended = code == EXTENDED;
    if (after_extended) {
        return;
    }
    if ((code & ~(uint32_t)RELEASED) == KEY_ALT) {
        alt_is_down = (code & RELEASED) == 0;
        return;
    }
    if (!is_extended && obey_key(code, alt_is_down)) {
        return;
    }
    const struct window *window = window_in_front();
    if (!window) {
        return;
    }
    if (window->is_whole) {
        send(window->box, is_extended, code);
    } else {
        tell(window, is_extended, code);
    }
    schedule_prefer(window->box);
}
