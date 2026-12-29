/* Starts a Pi in 32-bit code, and has the entries for interrupts. This is for any of the processors,
   from the ARM1176 of the first Pi and the Pi Zero. The Pi's own program loads the kernel at 8000
   and jumps there, but the kernel's addresses are from BASE up. Until the processor uses tables,
   every address here has BASE taken from it. */
        .syntax unified
        .arch_extension sec
        .fpu vfpv2
        .set BASE, 0xC0000000
        .set FRAME, 60                  /* struct registers, without the place and the flags */
        .set SECTION, 0x140E            /* 1 MB that is cached, and only for the kernel */
        .set FIRST_SECTIONS, 128        /* pi_main adds the rest */
        .set FIRST_PI, 0x20000000       /* where that has its registers, */
        .set SECOND_PI, 0x3F000000      /* and where the Pi 2 and 3 have */

        .section .boot, "ax"
        .arm
        .globl start
start:  mrs r0, cpsr
        and r1, r0, #0x1F
        cmp r1, #0x1A                   /* the mode for looking after other systems? */
        bne 1f
        bic r0, r0, #0x1F
        orr r0, r0, #0xD3               /* go to the usual one, without interrupts */
        msr spsr_cxsf, r0
        adr r0, 1f
        .word 0xE12EF300                /* msr elr_hyp, r0. The assembler has neither */
        .word 0xE160006E                /* eret */
1:      cpsid if, #0x13
        mrc p15, 0, r0, c0, c0, 0       /* which processor is this? */
        lsl r0, r0, #16
        lsr r0, r0, #20
        ldr r1, =0xB76                  /* the ARM1176 */
        ldr r7, =FIRST_PI
        cmp r0, r1
        beq 3f
        ldr r7, =SECOND_PI
        mrc p15, 0, r0, c0, c0, 5       /* which of the four processors? */
        tst r0, #3
2:      wfine
        bne 2b
3:      ldr r0, =bss_start - BASE
        ldr r1, =kernel_end - BASE
        mov r2, #0
4:      str r2, [r0], #4
        cmp r0, r1
        blo 4b

/* The memory appears twice: where it is, for as long as this needs it, and at the base. The table
   for the first is the one that pi_main has for no box at all, and will be cleared. */
        ldr r1, =tables_none - BASE
        ldr r2, =tables_sections - BASE
        add r3, r2, #(BASE >> 18)
        ldr r0, =SECTION
        mov r4, #FIRST_SECTIONS
5:      str r0, [r1], #4
        str r0, [r3], #4
        add r0, r0, #0x100000
        subs r4, r4, #1
        bne 5b
        ldr r1, =tables_none - BASE
        mcr p15, 0, r1, c2, c0, 0
        mcr p15, 0, r2, c2, c0, 1
        mov r0, #2                      /* the first is for a gigabyte, and the other for the rest */
        mcr p15, 0, r0, c2, c0, 2
        mov r0, #1
        mcr p15, 0, r0, c3, c0, 0
        mov r0, #0
        mcr p15, 0, r0, c7, c10, 4
        mcr p15, 0, r0, c8, c7, 0
        mcr p15, 0, r0, c7, c5, 0       /* and what it had of programs */
        mcr p15, 0, r0, c7, c5, 6
        mcr p15, 0, r0, c7, c10, 4
        mcr p15, 0, r0, c7, c5, 4
        mrc p15, 0, r0, c1, c0, 0
        ldr r1, =0xC01805               /* tables of the new kind, all caches, and any address */
        orr r0, r0, r1
        bic r0, r0, #2                  /* so a word needn't be at a multiple of 4 */
        mcr p15, 0, r0, c1, c0, 0
        mov r0, #0
        mcr p15, 0, r0, c7, c5, 4
        ldr pc, =with_tables

with_tables:
        ldr r0, =vectors
        mcr p15, 0, r0, c12, c0, 0
        mrc p15, 0, r0, c1, c0, 2       /* programs can use real numbers, */
        orr r0, r0, #0xF00000
        mcr p15, 0, r0, c1, c0, 2
        mov r0, #0
        mcr p15, 0, r0, c7, c5, 4
        mov r0, #0x40000000             /* and they are turned on */
        vmsr fpexc, r0
        ldr sp, =boot_stack_top
        mov fp, #0
        mov r0, r7
        bl pi_main

        .text
        .arm
        .balign 32
vectors:
        b vectors
        b illegal
        b call
        b code
        b data
        b vectors
        b irq
        b vectors

/* Puts struct registers on the kernel's stack, and calls the C. \after is how far the processor has
   gone past the place. The box has an SP and LR of its own. */
        .macro entry name, after, number
\name:  sub lr, lr, #\after
        srsdb sp!, #0x13
        cps #0x13
        sub sp, sp, #FRAME
        stmia sp, {r0-r12}
        mov r1, #\number
        b common
        .endm
        entry illegal, 4, 1
        entry call, 0, 2
        entry code, 4, 3
        entry data, 8, 4
        entry irq, 4, 5
common: add r0, sp, #52
        cps #0x1F
        stmia r0, {lr}
        str sp, [r0, #4]
        cps #0x13
        mov r5, lr                      /* the kernel's own, if that was interrupted */
        mov r0, sp
        and r4, sp, #4                  /* C wants the stack to be a multiple of 8 */
        sub sp, sp, r4
        bl interrupts_happened
        add sp, sp, r4                  /* it only returns if the kernel was interrupted */
        mov lr, r5
        ldmia sp, {r0-r12}
        add sp, sp, #FRAME
        rfeia sp!

/* void boot_resume(const struct registers *) */
        .globl boot_resume
boot_resume:
        ldr sp, =boot_stack_top
        ldr r1, [r0, #52]
        ldr r2, [r0, #56]
        cps #0x1F
        mov lr, r1
        mov sp, r2
        cps #0x13
        ldr lr, [r0, #60]
        ldr r2, [r0, #64]
        msr spsr_cxsf, r2
        clrex
        ldmia r0, {r0-r12}
        movs pc, lr

/* void boot_keep_floats(struct float_state *), and void boot_use_floats(const struct float_state *)
 */
        .globl boot_keep_floats
boot_keep_floats:
        vstmia r0!, {d0-d15}
        vmrs r1, fpscr
        str r1, [r0]
        bx lr
        .globl boot_use_floats
boot_use_floats:
        vldmia r0!, {d0-d15}
        ldr r1, [r0]
        vmsr fpscr, r1
        bx lr

        .bss
        .balign 16
        .space 65536
        .globl boot_stack_top
boot_stack_top:
