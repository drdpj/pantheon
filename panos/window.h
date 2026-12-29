/* Windows, for C programs that are compiled in Panos on Pantheon. In Panos this file is window-h.

   The program must be native, as new ones in Pantheon are. docs/panos-programs.md has more. Places
   are in dots from the top left corner of the picture. Colours are red * 65536 + green * 256 + blue.
   What returns a number returns a negative one if it fails. */

/* Flags for window_open, which can be added together. */
#define WINDOW_CAN_RESIZE 1
#define WINDOW_CAN_CLOSE 2

/* The kinds of event. */
#define WINDOW_KEY 1      /* character, code, modifiers, is_down */
#define WINDOW_POINTER 2  /* x, y, buttons */
#define WINDOW_SIZED 3    /* width, height: the user wants this size. See window_accept_size */
#define WINDOW_CHOSEN 4   /* has_keyboard */
#define WINDOW_CLOSING 5  /* the user pressed the x. The program should end, or close the window */

#define WINDOW_SHIFT 1    /* modifiers */
#define WINDOW_CONTROL 2
#define WINDOW_LEFT 1     /* buttons */
#define WINDOW_RIGHT 2
#define WINDOW_MIDDLE 4

struct window_event {
    int kind, window, ticks;                /* ticks are hundredths of a second */
    int character, code, modifiers, is_down;
    int x, y, buttons;                      /* those that are down */
    int width, height;
    int has_keyboard;
};

extern int window_open();        /* title, width, height, flags: returns the window's number */
extern int window_close();       /* window. When the program ends, all of its windows close */
extern int window_set_title();   /* window, title */
extern int window_choose();      /* window: brings it to the front, if the program is there */

extern int window_next_event();  /* &event, longest: waits for up to that many ticks. Returns 1, or
                                    0 if nothing happened */
extern int window_time();         /* &hour, &minute, &second: the time of day */
extern int window_accept_size(); /* window, width, height. The picture is empty after this */

extern int window_block();       /* window, left, top, width, height, colour */
extern int window_line();        /* window, x0, y0, x1, y1, thickness, colour */
extern int window_text();        /* window, left, top, text, colour: returns where the text ends.
                                    A character is 8 by 16 */
extern int window_changed();     /* window: shows what has been drawn since the last time */

extern int *window_dots();       /* window: its picture, with an int for the colour of each dot */
extern int window_row();         /* window: how many ints there are from one row to the next */
extern int window_width();       /* window */
extern int window_height();      /* window */
