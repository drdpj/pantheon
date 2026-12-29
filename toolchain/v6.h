/* What the parts for 32-bit ARM share. */
#ifndef V6_H
#define V6_H

#include "arm.h"

/* ---- v6_target.c ---- */

enum arm_help {
    HELP_DIVIDE_UNSIGNED, /* r2 and r0 by r3. The quotient goes to r0, and the rest to r2 */
    HELP_DIVIDE_SIGNED,   /* r0 by r3 */
    HELP_TO_UNSIGNED,     /* d7 to r12 and r3. d5 and d6 are lost */
    HELP_TO_SIGNED,
    HELP_COUNT,
};

/* Calls a procedure that goes at the end of the code, if the source needs it. */
void arm_call_help(enum arm_help which);

#endif
