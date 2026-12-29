/* Takes the place of decompile/x86/pc.h and decompile/pi/pi.h for the port's own files that a box
   can use as they are: the PC's keyboard, and each processor's exceptions. The compiler is told to
   read this first, and the names below keep the others out. */
#ifndef BOX_MACHINE_H
#define BOX_MACHINE_H

#include "../../decompile/hardware/hardware.h"
#include "../../decompile/panos/machine.h"
#include "../shared/calls.h"

#define PC_H
#define PI_H

/* A box has no ports. The only two that those files read are the keyboard's. (interrupts.c) */
uint8_t inb(uint16_t port);

void keyboard_interrupt(void); /* x86/keyboard.c */
void keyboard_start(void);

/* start.S calls this for every interrupt. */
struct interrupt_frame;
void interrupt(struct interrupt_frame *frame, uint32_t number);

#ifdef __i386__

/* What start.S and the kernel put on the stack for an interrupt. If this is changed, the program
   that was interrupted goes on with the changes. */
struct interrupt_frame {
    uint32_t edi, esi, ebp, esp, ebx, edx, ecx, eax;
    uint32_t number;
    uint32_t error;
    uint32_t eip, cs, eflags;
};

void exception(struct interrupt_frame *frame); /* x86/exceptions.c */

static inline void box_exception(struct interrupt_frame *frame, uint32_t number)
{
    (void)number; /* it is in the frame */
    exception(frame);
}

/* Where the program will go on. */
static inline uintptr_t *box_place(struct interrupt_frame *frame)
{
    return &frame->eip;
}

#else

#include "../../decompile/pi/frame.h"

void exception(struct interrupt_frame *frame, enum exception kind); /* pi/exceptions.c */

static inline void box_exception(struct interrupt_frame *frame, uint32_t number)
{
    exception(frame, (enum exception)number);
}

static inline uintptr_t *box_place(struct interrupt_frame *frame)
{
    return &frame->pc;
}

/* pi/exceptions.c can also deal with a timer and look for registers, but a box has neither. */
static inline void timer_interrupt(void)
{
}

static inline uint32_t pi_read(uint32_t offset)
{
    return offset;
}

bool exception_try(uint32_t offset);

#endif

#endif
