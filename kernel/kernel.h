/* What the files of the kernel share.

   The kernel is above KERNEL_BASE in the memory of every box, and boxes can't touch it. It does one
   thing at a time: nothing interrupts it, except while it has nothing to do. So it needs no locks,
   and has one stack. A call that would have to wait returns LATER instead. */
#ifndef KERNEL_H
#define KERNEL_H

#include "../shared/calls.h"

#ifdef __i386__
#include "pc/machine.h"
#else
#include "pi/machine.h"
#endif

enum {
    MOST_MEMORY = 512 * 1024 * 1024,
};

/* ---- boot.S, or boot32.S or boot64.S ---- */

/* Goes on with a box. */
_Noreturn void boot_resume(const struct registers *registers);
extern uint8_t boot_stack_top[];
extern uint8_t kernel_end[];

/* ---- memory.c: pages of memory ---- */

/* Everything between two physical addresses is free. */
void memory_begin(uint32_t start, uint32_t end);
/* Returns a page of zeros, or null if there are no more. */
void *memory_take(void);
extern uint32_t memory_free_count; /* pages */
void memory_give_back(void *page);
/* The address that the processor's tables want, for something in the kernel. */
uint32_t memory_physical(const void *address);

/* ---- space.c: the memory of a box ---- */

struct space {
    entry_t *directory; /* a page */
    uint32_t pages;     /* how many it has, without tables */
    const struct image *image;
};

/* Returns false if there isn't enough memory. "shared" has the pages that the box will have at
   BOX_SHARED. They stay when the space ends. */
bool space_make(struct space *space, const struct image *image, void *const *shared);
void space_destroy(struct space *space);
void space_use(const struct space *space);
/* Sees that a box has all the pages of a piece of its memory. Returns false if it may not use them,
   or not in this way, or there is no more memory. */
bool space_prepare(struct space *space, uint32_t address, uint32_t length, bool writes);
/* Gives a box pages of zeros for the picture of a window, all at once. Both numbers are of whole
   pages. Returns false, and gives it none, if there isn't enough memory. */
bool space_add(struct space *space, uint32_t address, uint32_t length);
void space_remove(struct space *space, uint32_t address, uint32_t length);
/* Where the kernel can find the byte at an address of a box, or null if it has no page there. */
const uint8_t *space_find(const struct space *space, uint32_t address);

/* ---- box.c ---- */

/* No order of these is the best for every processor.
   NOLINTNEXTLINE(clang-analyzer-optin.performance.Padding) */
struct box {
    struct registers registers;
    struct float_state floats;
    struct space space;
    /* These are pages that it has from when it starts until it is free again. If it has stopped,
       all the rest has gone, but it can start again. */
    void *pages[SHARED_PAGES];
    struct shared *shared; /* the first of them */
    struct queue *queue;   /* events.c */
    uint32_t *sums;        /* picture.c: only if it has a Panos screen */
    const struct image *image;
    char name[16];
    char message[40]; /* why it stopped */
    enum box_program program;
    enum box_state state;
    uint32_t reason;    /* why it stopped */
    uint32_t used;      /* ticks in this second */
    uint32_t used_last; /* and in the last */
    uint32_t note;      /* that it is playing */
    bool has_screen;    /* the kernel shows its Panos screen */
    bool has_tick;      /* interrupts that it hasn't had yet */
    bool has_key;
    bool is_wanted; /* the user has asked for it, so its first window may come to the front */
    bool is_woken;  /* something else has happened that it may be waiting for */
};

extern struct box boxes[MOST_BOXES];
extern struct box *box_current; /* null if the kernel has nothing to do */

void box_start_all(const char *options);
/* Starts the program that the box had again. */
void box_start(struct box *box);
/* Starts a program in a free box. Returns the box's number, from 1, or CALL_NO_ROOM. */
int32_t box_start_new(enum box_program program, const char *command, uint32_t length,
                      bool is_wanted);
/* Ends what is in the box. If that is a program that ended by itself, and not Panos, the box is
   free. If not, it says why it stopped, until the user closes it. */
void box_stop(struct box *box, uint32_t reason);
/* Gives a box a Panos screen, if it has none yet. Returns false if there is no memory. */
bool box_show_screen(struct box *box);
/* Stops it if need be, and takes it away. */
void box_close(struct box *box);
void box_tick(void);
/* Has the box go on at its interrupt entry. Stops the box if it can't. */
void box_interrupt(struct box *box, uint32_t number, uint32_t error);
/* Has a waiting box look again. */
void box_wake_all(void);
void box_list(struct box_report *reports);

/* ---- box_pages.c ---- */

/* The boxes that aren't free. Whatever is done often only looks at these. */
extern struct box *boxes_used[MOST_BOXES];
extern uint32_t boxes_used_count;
/* Returns false if there is no memory. */
bool box_take_pages(struct box *box);
void box_forget_pages(struct box *box);

/* ---- schedule.c ---- */

/* A hundredth of a second has gone. */
void schedule_tick(void);
/* This box should go on next, as someone is typing at it. */
void schedule_prefer(struct box *box);
/* The box begins again, so its numbers in the processor are no use. */
void schedule_forget(const struct box *box);
/* Goes on with whichever box has its turn. */
_Noreturn void schedule_go_on(void);

/* ---- kernel.c ---- */

/* The machine is ready, but for its screen and interrupts. Starts all the rest. "begin" has the
   interrupts begin. */
_Noreturn void kernel_begin(const char *options, void (*begin)(void));
/* A hundredth of a second has gone. */
void kernel_tick(void);
extern uint32_t kernel_ticks;

/* ---- machine.c in pc/ or pi/: what the processor does ---- */

struct call_arguments {
    uint32_t number;
    uint32_t a, b, c, d;
};

/* Has the box begin at the start of its program. */
void machine_begin(struct box *box);
/* Has the box go on at its interrupt entry. Returns false if its stack isn't in its memory. */
bool machine_interrupt(struct box *box, uint32_t number, uint32_t error);
/* CALL_END_INTERRUPT: goes on with what was interrupted. */
void machine_end_interrupt(struct box *box, uint32_t address);
/* What the box has just asked for. */
struct call_arguments machine_get_call(const struct box *box);
void machine_set_result(struct box *box, int32_t result);
/* The registers for real numbers. */
void machine_keep_floats(struct float_state *floats);
void machine_use_floats(const struct float_state *floats);
/* The directory of a box, or null for none. */
void machine_use_directory(const entry_t *directory);
void machine_begin_directory(entry_t *directory);
/* The box has put a program in this piece of its memory, which it may use. */
void machine_sync_code(uint32_t address, uint32_t length);
/* Waits for an interrupt, and deals with it. */
void machine_wait(void);
_Noreturn void machine_halt(void);

/* ---- calls.c ---- */

void calls_obey(struct box *box);

/* ---- video.c in pc/ or pi/ ---- */

/* The PC's chip wants a width that 8 goes into. */
enum {
    SCREEN_WIDTH = 1600,
    SCREEN_HEIGHT = 1024,
};

/* Returns the screen, with a word for each dot, or null if there is none that this can
   use. */
uint32_t *video_start(void);

/* ---- front.c: the keyboard. desktop.h has the rest of what is on the screen ---- */

/* The keyboard has sent a byte. */
void front_key(uint8_t code);
/* The box won't hear of the keys that are down now being let go. */
void front_release_keys(struct box *box);

/* ---- calls.c, too: the speaker has the front box's note ---- */

void sound_play_for(const struct box *box);

/* ---- disc.c ---- */

uint32_t disc_size(uint32_t number);
bool disc_read(uint32_t number, uint32_t block, uint32_t count, uint8_t *to);
bool disc_write(uint32_t number, uint32_t block, uint32_t count, const uint8_t *from);
bool disc_is_locked_by(const struct box *box);
int32_t disc_lock(const struct box *box);
int32_t disc_unlock(const struct box *box, bool changed);
/* The box has gone. */
void disc_forget(const struct box *box);

/* ---- The files that are open: open_files.c ---- */

/* A box has a file open, for writing or not. Returns false if it may not, as another has it. */
bool open_files_add(const struct box *box, uint32_t disc, const char *path, uint32_t length,
                    bool writes);
/* The same arguments again. Returns false if it wasn't open. */
bool open_files_remove(const struct box *box, uint32_t disc, const char *path, uint32_t length,
                       bool writes);
/* Returns false if another box has this file open, or one in this directory. */
bool open_files_can_change(const struct box *box, uint32_t disc, const char *path, uint32_t length);
void open_files_forget(const struct box *box);

/* ---- Blocks that were read lately: recent.c ---- */

/* Returns false if this one isn't there. */
bool recent_get(uint32_t disc, uint32_t block, uint8_t *to);
void recent_keep(uint32_t disc, uint32_t block, const uint8_t *from);
void recent_forget(uint32_t disc, uint32_t block, uint32_t count);

/* ---- cache.c: pages of the discs, in memory ---- */

enum {
    MOST_DISCS_KEPT = 4,
};

/* These are for whole pages. "block" is the first of the disc's blocks. */
bool cache_read(uint32_t disc, uint32_t block, uint8_t *to);
/* Writes it later. A summary only goes to the disc when everything else has. */
bool cache_write(uint32_t disc, uint32_t block, const uint8_t *from, bool is_summary);
bool cache_is_written(uint32_t disc, uint32_t block);
void cache_forget(uint32_t disc, uint32_t block);
void cache_forget_all(uint32_t disc, uint32_t block, uint32_t count);
/* Writes everything now. Returns false if it can't. */
bool cache_sync(uint32_t disc);
void cache_tick(void);

/* ---- pipe.c ---- */

int32_t pipe_open(const struct box *box, const char *name, uint32_t length, bool writes);
int32_t pipe_read(const struct box *box, uint32_t number, uint8_t *to, uint32_t room);
int32_t pipe_write(const struct box *box, uint32_t number, const uint8_t *from, uint32_t length);
int32_t pipe_count(const struct box *box, uint32_t number);
int32_t pipe_close(const struct box *box, uint32_t number, bool writes);
void pipe_forget(const struct box *box);

/* ---- log.c: the serial port ---- */

void log_text(const char *text);
void log_number(uint32_t number);
void log_line(const struct box *box, const char *text, uint32_t length);
_Noreturn void log_panic(const char *text, uint32_t number);

/* ---- bytes.c in pc/ or pi/ ---- */

/* Neither piece may be part of the other. */
void copy_bytes(void *to, const void *from, uint32_t length);
void clear_bytes(void *to, uint32_t length);

#endif
