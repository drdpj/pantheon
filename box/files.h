/* The file browser. It is Panos too, so it sees files as Panos does, but it has a window of its own
   and no prompt. files.c has its main part. */
#ifndef FILES_H
#define FILES_H

#include "../windows/draw.h"

enum {
    FILES_MOST = 1000, /* in one directory */
    FILES_PATH = 256,
    FILES_NAME = 24,
};

enum files_kind {
    FILES_DISC,
    FILES_DIRECTORY,
    FILES_PROGRAM,
    FILES_TEXT,
    FILES_OTHER,
};

struct files_item {
    char name[FILES_NAME];
    char date[20]; /* or empty. For a disc, whose kind it is */
    uint32_t length;
    enum files_kind kind;
};

/* What typing does. */
enum files_mode {
    FILES_BROWSING,
    FILES_MAKING,   /* typing a new directory's name */
    FILES_RENAMING, /* or a new name for a file */
    FILES_DELETING, /* waiting for Return */
};

struct files {
    window_t window;
    struct window_picture picture;
    char path[FILES_PATH]; /* or empty, for the list of discs */
    struct files_item items[FILES_MOST];
    uint32_t count;
    uint32_t chosen; /* or FILES_MOST */
    uint32_t first;  /* the item at the top of the window */
    enum files_mode mode;
    char typed[FILES_NAME];
    char message[80];
    char copied[FILES_PATH]; /* the file that "Paste" will copy */
};

extern struct files files;

/* ---- files.c ---- */

_Noreturn void files_run(void);

/* ---- files_list.c ---- */

/* Reads the directory again. What was chosen stays so, if it is still there. */
void files_read(void);
void files_go(const char *path);
void files_go_up(void);
/* Puts a name after the path. Returns false if there isn't room. */
bool files_join(char *to, const char *name);
void files_choose(uint32_t item);

/* ---- files_draw.c ---- */

enum files_button {
    FILES_UP,
    FILES_NEW,
    FILES_RENAME,
    FILES_DELETE,
    FILES_COPY,
    FILES_PASTE,
    FILES_BUTTON_COUNT,
};

void files_draw(void);
uint32_t files_rows(void); /* how many items there is room for */
/* What is at a place in the window. Both return false if there is nothing of that kind. */
bool files_button_at(int32_t x, int32_t y, enum files_button *button);
bool files_item_at(int32_t x, int32_t y, uint32_t *item);
/* If this is where the window can be moved through the list, returns the item that should be at the
   top. */
bool files_bar_at(int32_t x, int32_t y, uint32_t *first);

/* ---- files_work.c ---- */

void files_say(const char *message);
/* Goes into a directory, or starts something in a new box. */
void files_open(void);
void files_press(enum files_button button);
/* The user has finished typing a name, or has agreed to something. */
void files_finish(void);

#endif
