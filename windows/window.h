/* A SKETCH: nothing here works yet. It is what a program would call to have windows on the screen.
   docs/windows.md says why it is like this, and what the kernel would need.

   A window belongs to a box. The box draws in memory that it shares with the kernel, and says what
   has changed. The kernel puts windows on the screen, moves them, and draws their frames. It tells
   the box what happens to its windows with events, which the box takes from a queue when it likes.

   Procedures that return a window_t or an int32_t return a negative number if they fail. */
#ifndef WINDOW_H
#define WINDOW_H

#include <stdbool.h>
#include <stdint.h>

typedef int32_t window_t; /* one of the box's windows, from 0 */

enum {
    WINDOW_TITLE_SIZE = 48,
    WINDOW_MOST = 16, /* for each box */
};

enum window_error {
    WINDOW_NO_ROOM = -1, /* too many windows, or too little memory */
    WINDOW_BAD_SIZE = -2,
    WINDOW_NOT_YOURS = -3,
};

/* A rectangle, in dots from the top left corner of whatever it is in. */
struct window_area {
    int32_t left;
    int32_t top;
    uint32_t width;
    uint32_t height;
};

/* ---- Opening ---- */

/* How each dot is kept. */
enum window_format {
    WINDOW_NUMBERED, /* a byte: one of 256 colours, as BBC pictures have */
    WINDOW_COLOURED, /* a word: 16_RRGGBB */
};

/* What the user may do with it. These can be added together. */
enum window_flags {
    WINDOW_CAN_RESIZE = 1u << 0,
    WINDOW_CAN_CLOSE = 1u << 1, /* has a close button. The box decides what that does */
    WINDOW_NO_FRAME = 1u << 2,  /* for menus. It goes when another window is chosen */
};

struct window_description {
    char title[WINDOW_TITLE_SIZE]; /* with a zero byte at its end */
    uint32_t width;                /* of the picture, without the frame */
    uint32_t height;
    enum window_format format;
    uint32_t flags;
};

/* Opens a window, in a place that the kernel chooses. It isn't shown until the first
   window_changed, so nobody sees it empty. */
window_t window_open(const struct window_description *description);
int32_t window_close(window_t window);
int32_t window_set_title(window_t window, const char *title);
/* Asks for the window to be in front, and to have the keyboard. The kernel only does that if the
   box has the keyboard already, so that no program can take what is being typed to another. */
int32_t window_choose(window_t window);

/* ---- Drawing ---- */

/* Where to draw. It stays the same until the window's size changes. */
struct window_picture {
    void *dots;
    uint32_t width;
    uint32_t height;
    uint32_t row_bytes; /* from one row to the next, which may be more than the dots need */
};

int32_t window_picture(window_t window, struct window_picture *picture);
/* Shows what has been drawn in an area. The kernel copies it when it next draws the screen, so
   many small areas cost little. */
int32_t window_changed(window_t window, const struct window_area *area);
/* Gives a number a colour, for WINDOW_NUMBERED. */
int32_t window_set_colour(window_t window, uint8_t number, uint32_t colour);

/* ---- Events ---- */

enum window_event_kind {
    WINDOW_KEY,     /* a key was pressed, or let go */
    WINDOW_POINTER, /* the pointer moved in the window, or a button changed */
    WINDOW_SIZED,   /* the user wants another size. window_accept_size agrees to it */
    WINDOW_CHOSEN,  /* it has the keyboard now, or has lost it */
    WINDOW_CLOSING, /* the user pressed the close button */
    WINDOW_MESSAGE, /* another box has sent something */
};

enum window_modifiers {
    WINDOW_SHIFT = 1u << 0,
    WINDOW_CONTROL = 1u << 1,
    WINDOW_ALT = 1u << 2,
};

struct window_event {
    enum window_event_kind kind;
    window_t window;
    uint32_t ticks; /* when it happened, in hundredths of a second */

    union {
        struct {
            uint32_t code;      /* which key it is, whatever is printed on it */
            uint32_t character; /* what it types, in Unicode, or 0 */
            uint32_t modifiers;
            bool is_down;
        } key;

        struct {
            int32_t x;
            int32_t y;
            uint32_t buttons; /* a bit for each that is down, from the left */
            int32_t wheel;
        } pointer;

        struct {
            uint32_t width;
            uint32_t height;
        } size;

        struct {
            bool has_keyboard;
        } chosen;

        struct {
            uint32_t from; /* the number of the box */
            uint32_t words[4];
        } message;
    } is;
};

/* Takes the next event. Returns 1, or 0 if there is none. */
int32_t window_next_event(struct window_event *event);
/* The same, but waits for one, for up to some hundredths of a second. */
int32_t window_wait_event(struct window_event *event, uint32_t longest);
/* Agrees to a WINDOW_SIZED. The picture is a new one after this, and empty. */
int32_t window_accept_size(window_t window, uint32_t width, uint32_t height);

/* ---- Between boxes ---- */

/* Sends four words to another box. Larger things go through a pipe, whose name can be agreed on in
   this way. */
int32_t window_send(uint32_t box, const uint32_t words[4]);

#endif
