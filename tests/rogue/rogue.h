/* What the files of the rogue share. */
#ifndef ROGUE_H
#define ROGUE_H

#include "../../shared/calls.h"

enum {
    ROGUE_TRICK_COUNT = 8,
};

/* start.S: things that only a kernel may do, and calls with nonsense in registers that C can't
   change */
extern void (*const rogue_tricks[ROGUE_TRICK_COUNT])(void);
extern uint32_t rogue_exceptions; /* how many there have been */

/* numbers.c: the same numbers each time that the rogue runs */
uint32_t random_below(uint32_t limit);
/* An argument for a call: often an address on some edge, or a very large number. */
uint32_t random_odd(void);

#endif
