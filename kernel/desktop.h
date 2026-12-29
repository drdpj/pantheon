/* What the files that make the screen share: windows, their frames, the pointer, and events.

   There are two kinds of window. A program opens its own, with windows/window.h. Panos doesn't know
   about windows, so the kernel has one for the screen that a box with Panos draws, if there is
   anything on it. A box that has stopped has one of those too, to say why. */
#ifndef DESKTOP_H
#define DESKTOP_H

#include "kernel.h"
#include "../windows/window.h"

/* A rectangle on the screen. The right and bottom edges are just outside it. */
struct area {
    int32_t left;
    int32_t top;
    int32_t right;
    int32_t bottom;
};

/* The sizes of a frame's parts. */
enum {
    FRAME_EDGE = 2,
    FRAME_TITLE = 20,  /* above the picture, without the edge */
    FRAME_CORNER = 14, /* the part of the picture's corner that changes its size */
    DOCK_WIDTH = 68,   /* a window that is made as large as possible leaves these */
    TILES_HEIGHT = 68,
};

struct window {
    bool is_open;
    bool is_shown;
    bool is_small;      /* only a tile is shown: tile.c */
    bool is_full;       /* it was made as large as it can be, */
    struct area normal; /* and this is where it was. The size is that of the picture */
    bool is_whole;      /* the Panos screen, and not one of the box's own windows */
    struct box *box;
    uint32_t number; /* for the box */
    char title[WINDOW_TITLE_SIZE];
    uint32_t flags;
    int32_t left; /* where the picture is on the screen */
    int32_t top;
    uint32_t width; /* how much room the frame has for it */
    uint32_t height;
    uint32_t picture_width; /* what the box has drawn, which is different until it has agreed to a
                               new size */
    uint32_t picture_height;
    uint32_t dot_bytes; /* 1 or 4 */
    uint32_t colours[COLOUR_COUNT];
};

/* ---- window.c: the windows that there are ---- */

/* Shows its Panos screen, if it has one. Returns false if there is no memory for that. */
bool window_start_box(struct box *box);
/* Closes all the box's own windows, and shows why it stopped, unless it is free now. Returns false
   if there is no memory for that. */
bool window_stop_box(struct box *box);
/* Gives back the memory of a box's windows, which are all closed. */
void window_forget_box(const struct box *box);
/* Has the box begin a window in a place that is free. It isn't shown yet. Returns null if there is
   no memory. */
struct window *window_make(struct box *box, uint32_t number);
/* Chooses where it is on the screen. */
void window_place(struct window *window);
void window_show(struct window *window);
/* Closes it. If its picture is a program's own, that must be given back too. */
void window_hide(struct window *window);
/* The windows from the front to the back. Returns null after the last. */
struct window *window_at_depth(uint32_t depth);
/* The one with the keyboard, or null if there are none. */
struct window *window_in_front(void);
void window_bring_to_front(struct window *window);
/* The same, and the user has asked for it. So a program that is still starting stays behind it. */
void window_choose_this(struct window *window);
/* Brings a box to the front, if it has a window. */
void window_choose_box(const struct box *box);
/* Brings a window of a program to the front: the last of them if one is there already. Returns
   whether there is any. The name is only for PROGRAM_RUN. */
bool window_choose_program(uint32_t program, const char *name);
bool is_same_text(const char *a, const char *b);
/* Makes a window a tile, or brings it back. */
void window_make_small(struct window *window);
void window_bring_back(struct window *window);
/* Makes it as large as it can be, or as it was before. */
void window_make_full(struct window *window);
/* The windows that are tiles, from the left. Returns null after the last. */
struct window *window_tile(uint32_t number);
/* The desk's, or null. It is always in front of the others. */
struct window *window_dock(void);
/* Brings the window at the back to the front. */
void window_choose_next(void);
/* The front one that covers a dot, frame and all, or null. */
struct window *window_covering(int32_t x, int32_t y);
void window_move(struct window *window, int32_t left, int32_t top);
/* Changes how much room the frame has. */
void window_stretch(struct window *window, uint32_t width, uint32_t height);
struct area window_outside(const struct window *window);
/* The text has a zero byte at its end, or fills "size". The copy always has one. */
void copy_text(char *to, const char *from, uint32_t size);
void window_redraw(const struct window *window);
uint32_t window_picture_address(const struct window *window);
uint32_t window_row_bytes(uint32_t width, uint32_t dot_bytes);

/* ---- window_calls.c ---- */

struct window *window_find(struct box *box, uint32_t number);
int32_t window_call(struct box *box, uint32_t call, uint32_t a, uint32_t b, uint32_t c);

/* ---- screen.c: putting it all on the screen ---- */

/* Returns false if there is no screen. */
bool screen_start(void);
/* An area must be drawn again. This only makes a note of it. */
void screen_changed(struct area area);
void screen_all_changed(void);
/* Draws what has changed since the last time. */
void screen_refresh(void);
/* Shows the front picture of a box with twice the size and nothing else, or stops that. */
void screen_change_view(void);
bool screen_is_large(void);

/* ---- frame.c ---- */

enum frame_part {
    PART_PICTURE,
    PART_TITLE,
    PART_CLOSE,
    PART_SMALL, /* the button that makes it a tile */
    PART_FULL,
    PART_CORNER,
    PART_EDGE,
};

/* Which part of a window is at a place on the screen that it covers? */
enum frame_part frame_part_at(const struct window *window, int32_t x, int32_t y);
/* Draws what a row of the screen has of the frame, between two places. "row" is the whole row. */
void frame_draw_row(const struct window *window, int32_t y, int32_t from, int32_t to,
                    uint32_t *row);

/* ---- tile.c: windows that are only small pictures of themselves ---- */

void tile_draw_row(int32_t y, int32_t from, int32_t to, uint32_t *row);
/* The window that has a tile at this place, or null. */
struct window *tile_at(int32_t x, int32_t y);
/* What is in the window has changed, or there are more or fewer. */
void tile_changed(const struct window *window);
void tile_all_changed(void);

/* ---- picture.c: what is inside the frames ---- */

/* The colour of one dot. */
uint32_t picture_dot(const struct window *window, uint32_t x, uint32_t y);

/* The same, for the picture. */
void picture_draw_row(const struct window *window, int32_t y, int32_t from, int32_t to,
                      uint32_t *row);
/* Some dots of one of its lines, wherever the window is. */
void picture_draw_dots(const struct window *window, uint32_t x, uint32_t y, uint32_t count,
                       uint32_t *to);
/* The box has a new Panos screen. Returns false if there is no memory. */
bool picture_begin(struct box *box);
/* Looks for what has changed on the Panos screens. */
void picture_look(void);

/* ---- shapes.c: characters ---- */

enum {
    CHARACTER_WIDTH = 8,
    CHARACTER_HEIGHT = 16,
};

/* Whether a character has ink at a place. One that has no shape is empty. */
bool shape_has_ink(char c, uint32_t x, uint32_t y);

/* ---- pointer.c ---- */

/* The mouse is at a place on the screen now, with these buttons down. */
void pointer_set(int32_t x, int32_t y, uint32_t buttons);
/* It has moved by this much. */
void pointer_move(int32_t across, int32_t down, uint32_t buttons);
void pointer_draw_row(int32_t y, int32_t from, int32_t to, uint32_t *row);
/* The window is about to go. */
void pointer_forget(const struct window *window);

/* ---- events.c: the queue of each box ---- */

/* Adds an event for a window. If the queue is half full, only those that matter go in: a program
   that is told that a key was pressed must be told that it was let go. */
void events_add(const struct window *window, struct window_event event, bool matters);
/* Returns false if there are none. */
bool events_take(const struct box *box, struct window_event *event);
void events_forget_window(const struct window *window);
void events_forget(const struct box *box);

#endif
