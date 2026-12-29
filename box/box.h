/* What the files of the Panos image share. */
#ifndef BOX_H
#define BOX_H

#include "../../decompile/panos/panos.h"

/* wait.c: lets time pass until something happens outside the box. Events are dealt with here, and
   one can end the program. Returns the error of an event that Panos has still to deal with, or 0.
 */
result_t box_wait(void);

/* screen.c: a program that was started by itself has no Panos screen until something is written on
   it, or it waits for a key. These say whether there is one, that it is time for one, and that
   Panos has started, so what happens from now on counts. */
bool screen_is_shown(void);
void screen_is_wanted(void);
void screen_begin(void);

/* run.c: does what the command of a box with PROGRAM_RUN says. Returns if the user should have the
   prompt after that. */
void run_program(void);

/* paint.c: the command "pc:paint". */
void command_paint(const char *argument);

/* system.c: programs in the box make native programs from now on, and pcc is found. */
void choose_native(void);

/* window_library.c: a program begins, and has no windows. Returns something about the one that ran
   it, which is wanted again when it ends and its windows close. */
uint32_t window_library_begin(void);
void window_library_end(uint32_t windows_of_caller);

/* pipe_device.c: adds the device "pipe:". IO must have been started. */
void pipe_device_start(void);

#endif
