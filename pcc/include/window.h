/* Windows, for programs that pcc compiles. These are the same calls as in panos/window.h, which has
   more about each, but with their types. docs/panos-programs.md is about both. */
#ifndef _WINDOW_H
#define _WINDOW_H

/* Flags for window_open. */
enum { WINDOW_CAN_RESIZE = 1, WINDOW_CAN_CLOSE = 2 };

/* The kinds of event. */
enum { WINDOW_KEY = 1, WINDOW_POINTER, WINDOW_SIZED, WINDOW_CHOSEN, WINDOW_CLOSING };

/* Modifiers, and buttons. */
enum { WINDOW_SHIFT = 1, WINDOW_CONTROL = 2 };
enum { WINDOW_LEFT = 1, WINDOW_RIGHT = 2, WINDOW_MIDDLE = 4 };

struct window_event {
    int kind, window, ticks;
    int character, code, modifiers, is_down;
    int x, y, buttons;
    int width, height;
    int has_keyboard;
};

int window_open(const char *title, int width, int height, int flags);
int window_close(int window);
int window_set_title(int window, const char *title);
int window_choose(int window);
int window_next_event(struct window_event *event, int longest);
int window_accept_size(int window, int width, int height);
void window_time(int *hour, int *minute, int *second);

void window_block(int window, int left, int top, int width, int height, unsigned colour);
void window_line(int window, int x0, int y0, int x1, int y1, int thickness, unsigned colour);
int window_text(int window, int left, int top, const char *text, unsigned colour);
int window_changed(int window);

unsigned *window_dots(int window);
int window_row(int window);
int window_width(int window);
int window_height(int window);

#endif
