/* The box in front has the keyboard and the speaker. The kernel keeps a few keys for itself:

     F11             bring the next box to the front
     Alt with 1 to 4 bring that box to the front
     F12             give the front box the whole screen, or show all of them
     Alt with K      stop the front box
     Return          start the front box again, if it has stopped

   Everything else goes to the box as the keyboard sent it. */
#include "kernel.h"
#include "../../decompile/hardware/hardware.h"

/* The codes that the keyboard sends. The top bit is set when the key is let go. */
enum {
    RELEASED = 0x80,
    EXTENDED = 0xE0, /* the next code is another key */
    KEY_1 = 0x02,
    KEY_ENTER = 0x1C,
    KEY_CONTROL = 0x1D,
    KEY_K = 0x25,
    KEY_LEFT_SHIFT = 0x2A,
    KEY_RIGHT_SHIFT = 0x36,
    KEY_ALT = 0x38,
    KEY_F11 = 0x57,
    KEY_F12 = 0x58,
};

struct box *front;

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

/* A key that is held down now will be let go when another box is in front. So this box is told
   first that it has been. */
static void release_keys(struct box *box)
{
    send(box, false, KEY_LEFT_SHIFT | RELEASED);
    send(box, false, KEY_RIGHT_SHIFT | RELEASED);
    send(box, false, KEY_CONTROL | RELEASED);
    send(box, true, KEY_CONTROL | RELEASED);
}

/* Brings a box to the front, by its number from 1. */
void front_choose(uint32_t number)
{
    if (front) {
        release_keys(front);
    }
    front = &boxes[number - 1];
    hardware_play(front->note);
    picture_forget();
}

/* Does what a key of the kernel's own is for. Returns false if it is any other. */
static bool obey_key(uint8_t key, bool alt_is_down)
{
    if (key == KEY_F11) {
        front_choose((((uint32_t)(front - boxes) + 1) % MOST_BOXES) + 1);
    } else if (key == KEY_F12) {
        picture_change_view();
    } else if (alt_is_down && key >= KEY_1 && key < KEY_1 + MOST_BOXES) {
        front_choose((uint32_t)(key - KEY_1) + 1);
    } else if (alt_is_down && key == KEY_K) {
        if (front->state != BOX_STOPPED) {
            box_stop(front, STOPPED_BY_USER);
        }
    } else if (front->state == BOX_STOPPED && key == KEY_ENTER) {
        box_start(front);
    } else {
        return front->state == BOX_STOPPED;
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
    send(front, is_extended, code);
    schedule_prefer(front);
}
