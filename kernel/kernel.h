/* What the files of the kernel share.

   The kernel is above KERNEL_BASE in the memory of every box, and boxes can't touch it. It does one
   thing at a time: nothing interrupts it, except while it has nothing to do. So it needs no locks,
   and has one stack. A call that would have to wait returns LATER instead. */
#ifndef KERNEL_H
#define KERNEL_H

#include "../shared/calls.h"

/* All the PC's memory, up to MOST_MEMORY, can be reached from KERNEL_BASE up. */
#define KERNEL_BASE 0xC0000000u
#define SCREEN_BASE 0xF0000000u /* the video chip's memory */

enum {
    MOST_MEMORY = 512 * 1024 * 1024,
};

/* What the processor and boot.S put on the stack. The last two are only there if a box was going
   on, and not the kernel. */
struct registers {
    uint32_t edi, esi, ebp, unused, ebx, edx, ecx, eax;
    uint32_t number;
    uint32_t error;
    uint32_t eip, cs, eflags;
    uint32_t esp, ss;
};

/* ---- boot.S ---- */

/* Goes on with a box. */
_Noreturn void boot_resume(const struct registers *registers);
void boot_load_tables(void);
extern uint32_t boot_directory[]; /* the kernel's own page directory */
extern uint8_t boot_stack_top[];
extern const uint32_t boot_entries[];
extern uint8_t kernel_end[];

/* ---- memory.c: pages of memory ---- */

void memory_start(uint32_t size);
/* Returns a page of zeros, or null if there are no more. */
void *memory_take(void);
extern uint32_t memory_free_count; /* pages */
void memory_give_back(void *page);
/* The address that the processor's tables want, for something in the kernel. */
uint32_t memory_physical(const void *address);
/* Makes the video chip's memory appear at SCREEN_BASE. */
void memory_map_screen(uint32_t physical);

/* ---- space.c: the memory of a box ---- */

struct space {
    uint32_t *directory; /* a page */
    uint32_t pages;      /* how many it has, without tables */
    const struct image *image;
};

/* Returns false if there isn't enough memory. "size" is the image's, and "shared" what the box will
   have at BOX_SHARED. */
bool space_make(struct space *space, const struct image *image, struct shared *shared);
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

/* The x87's registers, as FNSAVE leaves them. */
struct float_state {
    uint32_t words[27];
};

struct box {
    struct registers registers;
    struct float_state floats;
    struct space space;
    struct shared *shared;
    const char *name;
    const struct image *image;
    enum box_state state;
    uint32_t reason; /* why it stopped */
    bool has_tick;   /* interrupts that it hasn't had yet */
    bool has_key;
    bool is_woken;      /* something else has happened that it may be waiting for */
    uint32_t used;      /* ticks in this second */
    uint32_t used_last; /* and in the last */
    uint32_t note;      /* that it is playing */
};

extern struct box boxes[MOST_BOXES];
extern struct box *box_current; /* null if the kernel has nothing to do */

void box_start_all(const char *options);
void box_start(struct box *box);
void box_stop(struct box *box, uint32_t reason);
/* Has the box go on at its interrupt entry. Stops the box if it can't. */
void box_interrupt(struct box *box, uint32_t number, uint32_t error);
/* Has a waiting box look again. */
void box_wake_all(void);
void box_list(struct box_report *reports);

/* ---- schedule.c ---- */

/* A hundredth of a second has gone. */
void schedule_tick(void);
/* This box should go on next, as someone is typing at it. */
void schedule_prefer(struct box *box);
/* The box begins again, so its numbers in the x87 are no use. */
void schedule_forget(const struct box *box);
/* Goes on with whichever box has its turn. */
_Noreturn void schedule_go_on(void);

/* ---- interrupts.c ---- */

void interrupts_begin(void);
extern uint32_t interrupts_ticks;

/* ---- keyboard.c: the controller that the keyboard and mouse are on ---- */

void keyboard_begin(void);
/* Sends a byte to the mouse, and returns its answer. */
uint8_t keyboard_ask_mouse(uint8_t byte);
/* Takes all that has arrived, from either of them. */
void keyboard_interrupt_happened(void);

/* ---- calls.c ---- */

void calls_obey(struct box *box);

/* ---- video.c: the video chip ---- */

/* The chip wants a width that 8 goes into. */
enum {
    SCREEN_WIDTH = 1600,
    SCREEN_HEIGHT = 1024,
};

/* Returns the screen, with a word for each dot, or null if the PC hasn't the right chip. */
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

/* ---- bytes.c ---- */

void copy_bytes(void *to, const void *from, uint32_t length);
void clear_bytes(void *to, uint32_t length);
void copy_text(char *to, const char *from, uint32_t size);

#endif
