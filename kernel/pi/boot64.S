/* Starts a Pi in AArch64 code, and has the entries for interrupts. The Pi's own program loads the
   kernel at 80000 and jumps there, but the kernel's addresses are from KERNEL_BASE up. Until the
   processor uses tables, only addresses that are found from the PC are any use here. */
        .set BASE, 0xFFFFFFFFC0000000
        .set FRAME, 272                 /* struct registers */
        .set BLOCK, 0x705               /* 2 MB that is cached, and only for the kernel */
        .set KINDS, 0x44FF00            /* registers, cached memory, and memory that isn't */
        .set FIRST_BLOCKS, 64           /* 128 MB. pi_main adds the rest */

        .section .boot, "ax"
        .globl start
start:  mrs x0, mpidr_el1               /* which of the four processors? */
        tst x0, #3
        b.eq 2f
1:      wfe
        b 1b
2:      mrs x0, CurrentEL
        cmp x0, #8                      /* the level for looking after other systems? */
        b.ne 3f
        mov x0, #(1 << 31)              /* the next level is AArch64 too */
        msr hcr_el2, x0
        mov x0, #0x33FF                 /* it doesn't look after real numbers */
        msr cptr_el2, x0
        ldr x0, =0x30D00800             /* no caches yet */
        msr sctlr_el1, x0
        mov x0, #0x3C5                  /* go to it, without interrupts */
        msr spsr_el2, x0
        adr x0, 3f
        msr elr_el2, x0
        eret
3:      msr spsel, #1
        adrp x0, bss_start
        adrp x1, kernel_end
4:      str xzr, [x0], #8
        cmp x0, x1
        b.lo 4b

/* The memory appears twice: where it is, for as long as this needs it, and at the base. The table
   for the first is the one that pi_main has for no box at all, and will be cleared. */
        adrp x1, tables_none
        adrp x2, tables_blocks
        adrp x3, tables_top
        add x4, x2, #3
        str x4, [x3, #24]               /* the last of the 4 GB that the kernel's addresses have */
        mov x0, #BLOCK
        mov x4, #FIRST_BLOCKS
5:      str x0, [x1], #8
        str x0, [x2], #8
        add x0, x0, #0x200000
        subs x4, x4, #1
        b.ne 5b
        ldr x0, =KINDS
        msr mair_el1, x0
        ldr x0, =0xB5203522             /* a gigabyte for boxes, and 4 for the kernel */
        msr tcr_el1, x0
        adrp x1, tables_none
        msr ttbr0_el1, x1
        msr ttbr1_el1, x3
        dsb sy
        ic iallu
        tlbi vmalle1
        dsb sy
        isb
        mrs x0, sctlr_el1
        mov x1, #0x1005                 /* tables, and both caches */
        orr x0, x0, x1
        msr sctlr_el1, x0
        isb
        ldr x0, =with_tables
        br x0

with_tables:
        mov x0, #(3 << 20)              /* programs can use real numbers */
        msr cpacr_el1, x0
        ldr x0, =vectors
        msr vbar_el1, x0
        isb
        ldr x0, =boot_stack_top
        mov sp, x0
        mov x29, #0
        mov x30, #0
        ldr x0, =0x3F000000             /* where a Pi 3 has its registers */
        bl pi_main

/* Every exception and interrupt comes here with a number: enum exception, or 0 if the processor has
   to be asked. */
        .text
        .macro entry number
        .balign 128
        sub sp, sp, #FRAME
        stp x0, x1, [sp]
        mov x1, #\number
        b common
        .endm
        .balign 2048
vectors:
        .rept 4                         /* from a stack that isn't used */
        entry 6
        .endr
        .rept 2                         /* from the kernel, and then from a box */
        entry 0
        entry 5
        entry 6
        entry 6
        .endr
        .rept 4                         /* from a box with 32-bit code, which there are none of */
        entry 6
        .endr
common: stp x2, x3, [sp, #16]
        stp x4, x5, [sp, #32]
        stp x6, x7, [sp, #48]
        stp x8, x9, [sp, #64]
        stp x10, x11, [sp, #80]
        stp x12, x13, [sp, #96]
        stp x14, x15, [sp, #112]
        stp x16, x17, [sp, #128]
        stp x18, x19, [sp, #144]
        stp x20, x21, [sp, #160]
        stp x22, x23, [sp, #176]
        stp x24, x25, [sp, #192]
        stp x26, x27, [sp, #208]
        stp x28, x29, [sp, #224]
        mrs x2, sp_el0
        mrs x3, elr_el1
        mrs x4, spsr_el1
        stp x30, x2, [sp, #240]
        stp x3, x4, [sp, #256]
        mov x0, sp
        mov x29, #0
        bl interrupts_happened
        mov x0, sp                      /* it only returns if the kernel was interrupted */
        add sp, sp, #FRAME
        b go_on

/* void boot_resume(const struct registers *) */
        .globl boot_resume
boot_resume:
        ldr x1, =boot_stack_top
        mov sp, x1
go_on:  ldp x30, x2, [x0, #240]
        ldp x3, x4, [x0, #256]
        msr sp_el0, x2
        msr elr_el1, x3
        msr spsr_el1, x4
        ldp x2, x3, [x0, #16]
        ldp x4, x5, [x0, #32]
        ldp x6, x7, [x0, #48]
        ldp x8, x9, [x0, #64]
        ldp x10, x11, [x0, #80]
        ldp x12, x13, [x0, #96]
        ldp x14, x15, [x0, #112]
        ldp x16, x17, [x0, #128]
        ldp x18, x19, [x0, #144]
        ldp x20, x21, [x0, #160]
        ldp x22, x23, [x0, #176]
        ldp x24, x25, [x0, #192]
        ldp x26, x27, [x0, #208]
        ldp x28, x29, [x0, #224]
        clrex
        ldp x0, x1, [x0]
        eret

/* void boot_keep_floats(struct float_state *), and void boot_use_floats(const struct float_state *)
 */
        .altmacro
        .macro floats what
        .irp n, 0, 2, 4, 6, 8, 10, 12, 14, 16, 18, 20, 22, 24, 26, 28, 30
        floats_pair \what, \n, %(\n + 1)
        .endr
        .endm
        .macro floats_pair what, a, b
        \what q\a, q\b, [x0], #32
        .endm
        .globl boot_keep_floats
boot_keep_floats:
        floats stp
        mrs x1, fpcr
        mrs x2, fpsr
        stp x1, x2, [x0]
        ret
        .globl boot_use_floats
boot_use_floats:
        floats ldp
        ldp x1, x2, [x0]
        msr fpcr, x1
        msr fpsr, x2
        ret

        .bss
        .balign 16
        .space 65536
        .globl boot_stack_top
boot_stack_top:
