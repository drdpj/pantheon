/* What the files of the rogue share. */
#ifndef ROGUE_H
#define ROGUE_H

#include "../../shared/calls.h"

/* start.S: calls with nonsense in registers that C can't change */
void rogue_bad_segments(void);
void rogue_bad_stack(void);
void rogue_odd_flags(void);
extern uint32_t rogue_exceptions; /* how many there have been */

/* numbers.c: the same numbers each time that the rogue runs */
uint32_t random_below(uint32_t limit);
/* An argument for a call: often an address on some edge, or a very large number. */
uint32_t random_odd(void);

#endif
