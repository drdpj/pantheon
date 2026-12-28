/* The start of the Panos image: its header, and the entry for the kernel's interrupts. calls.h
   says what the header has. */
        .set INTERRUPTS_ON, 0x200

        .section .header, "ax"
        .long 0x786F4250, start, interrupted, stack_top, image_data, image_end, 1

        .globl start
start:  call box_main

/* The kernel has put a number, an error, and what IRET takes on the stack. IRET leaves out whether
   interrupts are allowed, as a box can't say that to the processor. So the shared word is set
   first. If another interrupt happens between that and the IRET, it only uses a little more of the
   stack. */
interrupted:
        pushal
        cld
        pushl %esp
        call interrupt
        addl $4, %esp
        testl $INTERRUPTS_ON, 48(%esp)
        jz 1f
        call hardware_allow_interrupts
1:      popal
        addl $8, %esp
        iret

        .bss
        .balign 16
        .space 262144
stack_top:
