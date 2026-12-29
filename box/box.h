/* What the files of the Panos image share. */
#ifndef BOX_H
#define BOX_H

#include "../../decompile/panos/panos.h"

/* wait.c: lets time pass until something happens outside the box. Events are dealt with here, and
   one can end the program. Returns the error of an event that Panos has still to deal with, or 0.
 */
result_t box_wait(void);

/* window_library.c: a program begins, and has no windows. Returns something about the one that ran
   it, which is wanted again when it ends and its windows close. */
uint32_t window_library_begin(void);
void window_library_end(uint32_t windows_of_caller);

/* pipe_device.c: adds the device "pipe:". IO must have been started. */
void pipe_device_start(void);

#endif
