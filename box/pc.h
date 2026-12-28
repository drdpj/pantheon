/* Takes the place of decompile/x86/pc.h for the port's own files that a box can use as they are:
   the keyboard, and the processor's exceptions. The compiler is told to read this first, and the
   name below keeps the other out. */
#ifndef PC_H
#define PC_H

#include "../../decompile/hardware/hardware.h"
#include "../../decompile/panos/machine.h"

/* A box has no ports. The only two that those files read are the keyboard's. (keys.c) */
uint8_t inb(uint16_t port);

/* What start.S and the kernel put on the stack for an interrupt. If this is changed, the program
   that was interrupted goes on with the changes. */
struct interrupt_frame {
    uint32_t edi, esi, ebp, esp, ebx, edx, ecx, eax;
    uint32_t number;
    uint32_t error;
    uint32_t eip, cs, eflags;
};

void exception(struct interrupt_frame *frame); /* x86/exceptions.c */
void keyboard_interrupt(void);                 /* x86/keyboard.c */
void keyboard_start(void);

#endif
