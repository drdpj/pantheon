/* The start of the rogue's image. When the kernel tells it of an exception, it takes no notice, and
   goes on with the next thing. Then the tricks: things that only a kernel may do, and calls with
   nonsense in registers that C can't change. rogue.c calls one of them at random. */
        .set SHARED, 0x3400000          /* its first word says whether this can be interrupted */
        .set KERNEL, 0xC0100000
        .set END_INTERRUPT, 27

        .section .header, "ax"
        .long 0x786F4250, start, interrupted, stack_top, image_data, image_end, 0

        .globl start
        .globl rogue_tricks

#if defined(__i386__)

start:  jmp again
interrupted:
        incl rogue_exceptions
again:  movl $stack_top, %esp
        movw $0x23, %ax                 /* it may have spoilt these */
        movw %ax, %ds
        movw %ax, %es
        cld
        call rogue_main

rogue_tricks:
        .long stop_interrupts, halt, no_memory, reset, timer, segments, flags, stack

stop_interrupts:
        cli
        ret
halt:   hlt
        ret
no_memory:
        xorl %eax, %eax
        movl %eax, %cr3
        ret
reset:  movb $0xFE, %al
        outb %al, $0x64
        ret
timer:  int $32
        ret
segments:
        xorl %eax, %eax
        movw %ax, %ds
        movw %ax, %es
        movw %ax, %gs
        int $0x80
        movw $0x23, %ax
        movw %ax, %ds
        movw %ax, %es
        ret
flags:  pushl $0x44ED7                  /* nested task, alignment checks, backwards, and others */
        popfl
        xorl %eax, %eax
        int $0x80
        pushl $2
        popfl
        ret
stack:  movl $0, SHARED                 /* an interrupt would end a box with no stack */
        movl %esp, %edx
        movl $KERNEL, %esp
        xorl %eax, %eax
        int $0x80
        movl %edx, %esp
        ret

#elif defined(__aarch64__)

start:  b again
interrupted:
        ldr x0, =rogue_exceptions
        ldr w1, [x0]
        add w1, w1, #1
        str w1, [x0]
again:  ldr x0, =stack_top
        mov sp, x0
        bl rogue_main

        .balign 8
rogue_tricks:
        .quad stop_interrupts, halt, no_memory, reset, return, frame, bad_frame, stack

stop_interrupts:
        msr daifset, #2
        ret
halt:   wfi
        ret
no_memory:
        msr ttbr0_el1, xzr
        ret
reset:  smc #0
        ret
return: eret
frame:  sub sp, sp, #272                /* the end of an interrupt that never was, with odd flags */
        ldr x0, =again
        mov x1, #-1
        str x0, [sp, #248]
        stp x1, x1, [sp, #256]
        mov x1, sp
        mov x0, #END_INTERRUPT
        svc #0
        ret
bad_frame:
        ldr x1, =KERNEL
        mov x0, #END_INTERRUPT
        svc #0
        ret
stack:  ldr x3, =SHARED                 /* an interrupt would end a box with no stack */
        str wzr, [x3]
        mov x2, sp
        mov x1, #-3
        mov sp, x1
        mov x0, #0
        svc #0
        mov sp, x2
        ret

#else

        .syntax unified
        .arm
start:  b again
interrupted:
        ldr r0, =rogue_exceptions
        ldr r1, [r0]
        add r1, r1, #1
        str r1, [r0]
again:  ldr sp, =stack_top
        bl rogue_main

        .balign 4
rogue_tricks:
        .long stop_interrupts, mode, no_memory, reset, thumb, frame, bad_frame, stack

stop_interrupts:
        cpsid if
        bx lr
mode:   msr cpsr_cxsf, #0xD3
        bx lr
no_memory:
        mov r0, #0
        mcr p15, 0, r0, c2, c0, 0
        bx lr
reset:  mrc p15, 0, r0, c1, c0, 0
        bx lr
thumb:  ldr r2, =in_thumb + 1           /* a call from the other kind of code */
        bx r2
frame:  sub sp, sp, #68                 /* the end of an interrupt that never was, with odd flags */
        ldr r0, =again
        mvn r1, #0x2A0                  /* but not Thumb, or the wrong order of bytes */
        str r0, [sp, #56]
        str r1, [sp, #60]
        str r1, [sp, #64]
        mov r1, sp
        mov r0, #END_INTERRUPT
        svc #0
        bx lr
bad_frame:
        ldr r1, =KERNEL
        mov r0, #END_INTERRUPT
        svc #0
        bx lr
stack:  ldr r3, =SHARED                 /* an interrupt would end a box with no stack */
        mov r0, #0
        str r0, [r3]
        mov r2, sp
        mvn sp, #2
        svc #0
        mov sp, r2
        bx lr
        .ltorg
        .thumb
in_thumb:
        movs r0, #0
        svc #0
        bx lr
        .arm

#endif

        .bss
        .balign 16
        .space 16384
stack_top:
