/* Runs programs one after another, on a machine with nothing else: this is ../arm/start.S for
   AArch64, on QEMU's "virt" machine. See ../compare_arm.py. */
        .globl _start

        .equ STACKS, 0x47F00000

_start:
        /* What the processor does when something goes wrong. */
        ldr x0, =vectors
        msr vbar_el1, x0
        /* The registers for real numbers, for everybody. */
        mov x0, #0x300000
        msr cpacr_el1, x0
        isb
        /* The first GB is for devices, and the second is ordinary memory. Without a table it would
           all be as for a device, where words must be aligned. In a box they needn't be. */
        ldr x0, =memory_table
        ldr x1, =0x00000401
        str x1, [x0]
        ldr x1, =0x40000705
        str x1, [x0, #8]
        ldr x1, =0xFF00
        msr mair_el1, x1
        ldr x1, =0x803519
        msr tcr_el1, x1
        msr ttbr0_el1, x0
        isb
        tlbi vmalle1
        dsb sy
        isb
        /* The stack pointer can be at any multiple of 4, as in a box. */
        mrs x1, sctlr_el1
        ldr x2, =0x1005 /* both caches and the table */
        orr x1, x1, x2
        ldr x2, =0x1A
        bic x1, x1, x2
        msr sctlr_el1, x1
        isb
        mov x24, #0
next:
        ldr x25, =table
        ldr w0, [x25]
        cmp w24, w0
        b.hs finish
        ldr x0, =STACKS
        mov sp, x0
        ldr x0, =running
        str w24, [x0]
        ldr x0, =begins
        bl write_text
        add x25, x25, x24, lsl #2
        ldr w9, [x25, #4]
        /* These must be the same after a procedure. */
        ldr w19, =0x12345604
        add w20, w19, #1
        add w21, w19, #2
        add w29, w19, #3
        fmov d8, x19
        str xzr, [sp, #-8]!
        blr x9
        mov w23, w0
        ldr w0, =0x12345604
        fmov x1, d8
        cmp w1, w0
        ccmp w19, w0, #0, eq
        add w0, w0, #1
        ccmp w20, w0, #0, eq
        add w0, w0, #1
        ccmp w21, w0, #0, eq
        add w0, w0, #1
        ccmp w29, w0, #0, eq
        b.eq 1f
        ldr x0, =spoilt
        bl write_text
1:      ldr x0, =STACKS - 8
        mov x1, sp
        cmp x0, x1
        b.eq ended
        ldr x0, =lost_stack
        bl write_text
ended:
        bl write_result
        ldr x0, =running
        ldr w24, [x0]
        add w24, w24, #1
        b next

failed:
        ldr x0, =STACKS
        mov sp, x0
        ldr x0, =crashed
        bl write_text
        mov w23, #0
        b ended

/* Writes the text at x0, which ends with a 0. */
write_text:
        mov x1, x0
        mov w0, #4
        hlt #0xF000
        ret

/* Writes the word in w23 in hexadecimal. */
write_result:
        ldr x1, =digits
        mov w2, #28
1:      lsr w3, w23, w2
        and w3, w3, #15
        add w4, w3, #'0'
        add w5, w3, #'a' - 10
        cmp w3, #10
        csel w3, w4, w5, lo
        strb w3, [x1], #1
        subs w2, w2, #4
        b.pl 1b
        ldr x0, =result
        b write_text

finish:
        ldr x0, =all_done
        bl write_text
        ldr x1, =exit
        mov w0, #0x18
        hlt #0xF000
        b finish

/* int putchar(int c), as the programs call it: the argument is on the stack. Then this changes
   everything that a call may change. */
        .globl putchar
putchar:
        ldr w0, [sp]
        ldr x1, =character
        strb w0, [x1]
        mov w0, #3
        hlt #0xF000
        ldr x1, =0xDEADDEAD
        mov x2, x1
        mov x9, x1
        mov x10, x1
        mov x11, x1
        mov x16, x1
        mov x17, x1
        fmov d16, x1
        fmov d17, x1
        ldr w0, [sp]
        ret

        .balign 2048
vectors:
        .rept 16
        b failed
        .balign 128
        .endr

        .data
begins: .asciz "\n@begin\n"
crashed: .asciz "\n@crashed"
spoilt: .asciz "\n@spoilt a register"
lost_stack: .asciz "\n@lost the stack"
result: .ascii "\n@result "
digits: .asciz "00000000\n"
all_done: .asciz "\n@end\n"
character: .byte 0
        .balign 8
running: .word 0, 0
exit:   .quad 0x20026, 0
        .balign 4096
memory_table:
        .skip 4096
