/* The start of the Panos image: its header, and the entry for the kernel's interrupts. calls.h
   says what the header has. */
#define CALL_END_INTERRUPT 27

        .section .header, "ax"
        .long 0x786F4250, start, interrupted, stack_top, image_data, image_end, 1

        .globl start
#if defined(__i386__)

        .set INTERRUPTS_ON, 0x200

start:  call box_main

/* The kernel has put a number, an error, and what IRET takes on the stack. IRET leaves out whether
   interrupts are allowed, as a box can't say that to the processor. So the shared word is set
   first. If another interrupt happens between that and the IRET, it only uses a little more of the
   stack. */
interrupted:
        pushal
        cld
        movl %esp, %eax
        pushl 32(%esp)                  /* the number */
        pushl %eax
        call interrupt
        addl $8, %esp
        testl $INTERRUPTS_ON, 48(%esp)
        jz 1f
        call hardware_allow_interrupts
1:      popal
        addl $8, %esp
        iret

#elif defined(__aarch64__)

start:  bl box_main

/* The kernel has kept every register. Its address for them is in x0, which is also the stack. */
interrupted:
        mov x19, x0
        bl interrupt
        mov x1, x19
        mov x0, #CALL_END_INTERRUPT
        svc #0

#else

        .syntax unified
        .arm
start:  bl box_main

/* The same, with r0. C wants the stack to be a multiple of 8. */
interrupted:
        mov r4, r0
        bic sp, sp, #7
        bl interrupt
        mov r1, r4
        mov r0, #CALL_END_INTERRUPT
        svc #0

#endif

        .bss
        .balign 16
        .space 262144
stack_top:
