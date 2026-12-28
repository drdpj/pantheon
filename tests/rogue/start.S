/* The start of the rogue's image. When the kernel tells it of an exception, it takes no notice, and
   goes on with the next thing. */
        .section .header, "ax"
        .long 0x786F4250, start, interrupted, stack_top, image_data, image_end, 0

        .globl start
start:  jmp again
interrupted:
        incl rogue_exceptions
again:  movl $stack_top, %esp
        movw $0x23, %ax                 /* it may have spoilt these */
        movw %ax, %ds
        movw %ax, %es
        cld
        call rogue_main

/* void rogue_bad_segments(void), and void rogue_bad_stack(void): calls with nonsense in registers
   that C can't change */
        .globl rogue_bad_segments
rogue_bad_segments:
        xorl %eax, %eax
        movw %ax, %ds
        movw %ax, %es
        movw %ax, %gs
        int $0x80
        movw $0x23, %ax
        movw %ax, %ds
        movw %ax, %es
        ret

        .globl rogue_bad_stack
rogue_bad_stack:
        movl $0, 0x3400000              /* an interrupt would end a box with no stack */
        movl %esp, %edx
        movl $0xC0100000, %esp
        xorl %eax, %eax
        int $0x80
        movl %edx, %esp
        ret

        .globl rogue_odd_flags
rogue_odd_flags:
        pushl $0x44ED7                  /* nested task, alignment checks, backwards, and others */
        popfl
        xorl %eax, %eax
        int $0x80
        pushl $2
        popfl
        ret

        .bss
        .balign 16
        .space 16384
stack_top:
