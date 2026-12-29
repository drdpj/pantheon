/* What the kernel and the programs in its boxes agree on.

   A box is a program with memory of its own. It asks the kernel for things with a call, which has a
   number and up to four arguments. On x86 that is interrupt CALL: the number goes in EAX, and the
   arguments in EBX, ECX, EDX and ESI. The result comes back in EAX. On ARM it is SVC, with the same
   things in registers 0 to 4, and the result in 0.

   The kernel also interrupts a box, as a machine interrupts a kernel, and goes on at the entry that
   the box's image names. On x86 it puts the same words on the box's stack that the processor would,
   and the box ends that with an ordinary IRET. On ARM it puts a struct interrupt_frame there, with
   its address in register 0 and the number in 1. That is in decompile/pi/frame.h, as are the
   numbers of the exceptions. Bit 7 of its flags is set if the box didn't allow interrupts, as the
   processor has that. The box can change all of it, and ends with CALL_END_INTERRUPT. */
#ifndef CALLS_H
#define CALLS_H

#include <stdbool.h>
#include <stdint.h>

enum {
    CALL = 0x80,      /* the interrupt, on x86 */
    MOST_BOXES = 100, /* memory is what really limits them */
    DESK_BOX = 99,    /* the last is always for the desk, which has the dock */
    PAGE_SIZE = 4096,
};

/* ---- Memory ---- */

/* A box can use any address below BOX_MEMORY_END. The kernel gives it a page of zeros when it first
   touches one, and so it does for the picture. What it shares with the kernel is above that, and so
   are its windows. */
enum {
    BOX_IMAGE = 0x1000000, /* below this is all for Panos and its programs */
    BOX_MEMORY_END = 0x3000000,
    BOX_SHARED = 0x3400000,
    BOX_PICTURE = 0x3800000, /* the Panos screen: a byte for each dot */
    BOX_WINDOWS = 0x10000000,
    WINDOW_ROOM = 0x800000, /* for each window, so the first is at BOX_WINDOWS */
};

/* An image begins with this. The program before "data" can only be read. */
enum {
    IMAGE_MAGIC = 0x786F4250,
};

struct image {
    uint32_t magic;
    uint32_t start;     /* where the program begins */
    uint32_t interrupt; /* where the kernel interrupts it, or 0 for never */
    uint32_t stack;     /* the first address after its stack */
    uint32_t data;
    uint32_t end;         /* of what is in the image. Zeros follow */
    uint32_t has_picture; /* whether the kernel should show a Panos screen */
};

/* ---- Interrupts ---- */

/* 0 to 31 are the processor's exceptions. On x86 they have its own numbers, and on ARM those of
   decompile/pi/frame.h. */
enum {
    INTERRUPT_TIMER = 32, /* a hundredth of a second, or more, has gone */
    INTERRUPT_KEY = 33,   /* there is something in the queue of keys */
};

/* ---- Programs ---- */

/* What a box can run. Panos, a program and the files are the same image, which looks at "program"
   in struct shared. */
enum box_program {
    PROGRAM_PANOS, /* its command is typed at the prompt, a line at a time */
    PROGRAM_MONITOR,
    PROGRAM_RUN, /* a program for Panos, without a Panos screen until it wants one. Its command has
                    two lines: a directory, or nothing, and what would be typed at the prompt. With
                    a
                    '!' in front of that, the box ends when the program does */
    PROGRAM_FILES, /* its command is the directory to show */
    PROGRAM_DESK,
    PROGRAM_COUNT,
};

/* ---- What a box shares with the kernel ---- */

enum {
    PICTURE_WIDTH = 640,
    PICTURE_HEIGHT_SHOWN = 512,
    TEXT_COLUMNS = 80,
    TEXT_ROWS = 32,
    KEY_QUEUE_SIZE = 64,
    COLOUR_COUNT = 256,
    OPTIONS_SIZE = 64,
    COMMAND_SIZE = 512,
};

/* The empty part is before the text, so that the kernel needs only the first page.
   NOLINTNEXTLINE(clang-analyzer-optin.performance.Padding) */
struct shared {
    /* Whether the box can be interrupted. Exceptions happen all the same. If the kernel would have
       interrupted it, but may not, it sets "is_held". The box then makes a CALL_DELIVER once it
       allows interrupts again. */
    volatile uint32_t allowed;
    volatile uint32_t is_held;
    volatile uint32_t ticks; /* hundredths of a second since the start */
    uint32_t number;         /* of the box, from 1 */
    char options[OPTIONS_SIZE];

    /* What the keyboard has sent. The kernel puts bytes in, and the box takes them out. */
    volatile uint32_t key_in;
    volatile uint32_t key_out;
    volatile uint8_t keys[KEY_QUEUE_SIZE];

    volatile uint32_t colours[COLOUR_COUNT]; /* of the Panos screen, as 16_RRGGBB */
    volatile uint32_t cursor_x;
    volatile uint32_t cursor_y;

    volatile uint32_t has_keyboard; /* it is in front, so typing goes to it */
    uint32_t program;               /* enum box_program: which the box runs */
    char command[COMMAND_SIZE]; /* what it should do first, or empty. That depends on the program */

    /* The text on the screen, for programs that test the system. The kernel itself only uses the
       page before this. */
    volatile uint16_t cells[TEXT_ROWS * TEXT_COLUMNS] __attribute__((aligned(PAGE_SIZE)));
};

enum {
    SHARED_PAGES = sizeof(struct shared) / PAGE_SIZE,
};

/* ---- Calls ---- */

enum call {
    CALL_DELIVER = 0, /* nothing, but any interrupt that was held can happen now */
    CALL_WAIT,        /* waits until something has happened */
    CALL_STOP,        /* ends the box */
    CALL_LOG,         /* writes a line to the serial port:   text, length */
    CALL_DATE,        /* the date and time:   struct calls_date * */
    CALL_PLAY,        /* a note, if the box is the one in front:   cycles a second, or 0 */

    CALL_DISC_SIZE,   /* returns how many blocks of 512 bytes a disc has:   disc */
    CALL_DISC_READ,   /* returns 1, or 0 if it fails:   disc, block, count, to */
    CALL_DISC_WRITE,  /* the same, with from */
    CALL_DISC_LOCK,   /* returns how often the discs have changed, or LATER if a box has them */
    CALL_DISC_UNLOCK, /* returns the same number:   whether they have been changed now */

    CALL_PIPE_OPEN,  /* returns a pipe, or an error:   name, length, whether to write */
    CALL_PIPE_READ,  /* returns how many bytes there were, or an error:   pipe, to, room */
    CALL_PIPE_WRITE, /* returns how many went in, or an error:   pipe, from, length */
    CALL_PIPE_COUNT, /* returns how many bytes can be read now:   pipe */
    CALL_PIPE_CLOSE, /* pipe, whether it is the end that writes */

    /* These have the types in windows/window.h, whose procedures say what they do. */
    CALL_WINDOW_OPEN,    /* struct window_description * */
    CALL_WINDOW_CLOSE,   /* window */
    CALL_WINDOW_TITLE,   /* window, char[WINDOW_TITLE_SIZE] */
    CALL_WINDOW_CHOOSE,  /* window */
    CALL_WINDOW_PICTURE, /* window, struct window_picture * */
    CALL_WINDOW_CHANGED, /* window, struct window_area * */
    CALL_WINDOW_COLOUR,  /* window, number, colour */
    CALL_WINDOW_SIZE,    /* window, width, height */
    CALL_WINDOW_EVENT,   /* takes one, and returns 1, or 0:   struct window_event * */

    CALL_LIST, /* describes the boxes:   struct box_report[MOST_BOXES] */
    CALL_CODE, /* there is a new program here, that the processor must see:   address, length */
    CALL_END_INTERRUPT, /* goes on with what was interrupted, on ARM:   struct interrupt_frame * */

    /* Pages of a disc that the kernel keeps, and writes later. The caller must have the lock. They
       return 1, or 0 if they fail.   disc, the first of 8 blocks */
    CALL_CACHE_READ,       /* and where to put it */
    CALL_CACHE_WRITE,      /* and where it is, and whether it must be written after all others */
    CALL_CACHE_IS_WRITTEN, /* does the disc have the last that was written? */
    CALL_CACHE_FORGET,     /* nobody will read it again, so it needn't be written */
    CALL_CACHE_SYNC,       /* writes everything on the disc now */

    CALL_BOX_START, /* returns the number of a new box, or an error:   enum box_program, command,
                       length. Only Panos, its programs, the files and the desk may do this */
    CALL_DESK_SHOW, /* brings a window of a program to the front, and returns whether there is one:
                       enum box_program, and for PROGRAM_RUN the program's name and its length. Only
                       the desk may */

    /* Files that are open, so that no other box changes them. These return 1, or 0 if another box
       has the file.   disc, path, length, whether it is open for writing */
    CALL_FILE_OPEN,
    CALL_FILE_CLOSE,
    CALL_FILE_CAN_CHANGE, /* for a directory too, with all that is in it */
    CALL_SCREEN_SHOW,     /* a program wants a Panos screen after all. Returns 0, or an error */
    /* New ones belong here, as programs have the numbers of the others in them. */
    CALL_COUNT,
};

enum {
    DISC_MOST_BLOCKS = 32, /* in one call, as nothing else goes on during it */
    OPEN_PATH_SIZE = 1024, /* the longest path of an open file */
};

/* Negative results. */
enum {
    LATER = -1,          /* wait, and ask again */
    PIPE_ENDED = -2,     /* all has been read, and the writer has closed it */
    PIPE_BROKEN = -3,    /* the reader has closed it */
    PIPE_IN_USE = -4,    /* another stream has this end */
    PIPE_NO_ROOM = -5,   /* there are too many pipes */
    CALL_NO_ROOM = -6,   /* there is no box, or no memory for it */
    CALL_REFUSED = -100, /* the arguments make no sense */
};

enum {
    PIPE_NAME_SIZE = 32,
};

struct calls_date {
    uint32_t year; /* from 1900 */
    uint32_t month;
    uint32_t day;
    uint32_t hour;
    uint32_t minute;
    uint32_t second;
};

enum box_state {
    BOX_FREE,    /* nothing is in it */
    BOX_STOPPED, /* it ended, or the kernel ended it */
    BOX_READY,   /* it can go on, or is going on now */
    BOX_WAITING,
};

struct box_report {
    char name[16];
    uint32_t state;
    uint32_t used;  /* how much of the last second it had, in hundredths */
    uint32_t pages; /* of memory */
    uint32_t in_front;
    uint32_t program; /* enum box_program */
    uint32_t reason;  /* for one that has stopped: the exception, or STOPPED_ITSELF */
};

enum {
    STOPPED_ITSELF = 256,
    STOPPED_BY_USER,
    STOPPED_NO_MEMORY,
};

#endif
