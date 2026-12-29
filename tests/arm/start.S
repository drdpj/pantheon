/* Runs programs one after another, on a machine with nothing else: see ../compare_arm.py.

   The table has a word for how many programs there are, and then the address of main in each. Before
   each one this writes a line with its number, and after it one with its result. If a program does
   something that it can't, that is its result. All of this goes to the host by QEMU's semihosting. */
        .syntax unified
        .arch armv6k
        .fpu vfpv2
        .arm
        .globl _start

STACKS = 0x07E00000
MEMORY_TABLE = 0x07F00000

_start:
        /* What the processor does when something goes wrong. */
        mov r0, #0
        adr r1, vectors
        mov r2, #16
1:      ldr r3, [r1], #4
        str r3, [r0], #4
        subs r2, r2, #1
        bne 1b
        /* The registers for real numbers, for everybody. */
        mrc p15, 0, r0, c1, c0, 2
        orr r0, r0, #0x00F00000
        mcr p15, 0, r0, c1, c0, 2
        mov r0, #0
        mcr p15, 0, r0, c7, c5, 4
        mov r0, #0x40000000
        vmsr fpexc, r0
        /* All memory is ordinary, in pieces of 1 MB. Without a table it would be as for a device,
           where words must be aligned. In a box they needn't be. */
        ldr r0, =MEMORY_TABLE
        ldr r1, =0x00000C0E
        mov r2, #4096
1:      str r1, [r0], #4
        add r1, r1, #0x00100000
        subs r2, r2, #1
        bne 1b
        ldr r0, =MEMORY_TABLE
        mcr p15, 0, r0, c2, c0, 0
        mov r0, #0
        mcr p15, 0, r0, c2, c0, 2
        mvn r0, #0
        mcr p15, 0, r0, c3, c0, 0
        mov r0, #0
        mcr p15, 0, r0, c8, c7, 0
        mrc p15, 0, r0, c1, c0, 0
        ldr r1, =0x00401005 /* with unaligned words, both caches and the table */
        orr r0, r0, r1
        bic r0, r0, #2
        mcr p15, 0, r0, c1, c0, 0
        mov r0, #0
        mcr p15, 0, r0, c7, c5, 4
        mov r8, #0
next:
        ldr r9, =table
        ldr r0, [r9]
        cmp r8, r0
        bhs finish
        cps #0x1F
        ldr sp, =STACKS
        ldr r0, =running
        str r8, [r0]
        ldr r0, =begins
        bl write_text
        add r9, r9, r8, lsl #2
        ldr r9, [r9, #4]
        /* These must be the same after a procedure. */
        ldr r4, =0x12345604
        add r5, r4, #1
        add r6, r4, #2
        add r11, r4, #7
        mov r0, #0
        push {r0}
        push {r0}
        blx r9
        mov r7, r0
        ldr r0, =0x12345604
        cmp r4, r0
        addeq r0, r0, #1
        cmpeq r5, r0
        addeq r0, r0, #1
        cmpeq r6, r0
        addeq r0, r0, #5
        cmpeq r11, r0
        ldrne r0, =spoilt
        blne write_text
        ldr r0, =STACKS - 8
        cmp sp, r0
        ldrne r0, =lost_stack
        blne write_text
        mov r0, r7
ended:
        bl write_result
        ldr r0, =running
        ldr r8, [r0]
        add r8, r8, #1
        b next

failed:
        cps #0x1F
        ldr sp, =STACKS
        ldr r0, =crashed
        bl write_text
        mov r0, #0
        b ended

vectors:
        ldr pc, [pc, #24]
        ldr pc, [pc, #24]
        ldr pc, [pc, #24]
        ldr pc, [pc, #24]
        ldr pc, [pc, #24]
        ldr pc, [pc, #24]
        ldr pc, [pc, #24]
        ldr pc, [pc, #24]
        .word failed, failed, failed, failed, failed, failed, failed, failed

/* Writes the text at r0, which ends with a 0. */
write_text:
        push {r4, lr}
        mov r1, r0
        mov r0, #4
        svc 0x123456
        pop {r4, pc}

/* Writes the word in r0 in hexadecimal. */
write_result:
        push {r4, r5, r6, lr}
        ldr r4, =digits
        mov r5, #28
1:      lsr r1, r0, r5
        and r1, r1, #15
        cmp r1, #10
        addlo r1, r1, #'0'
        addhs r1, r1, #'a' - 10
        strb r1, [r4], #1
        subs r5, r5, #4
        bpl 1b
        ldr r0, =result
        bl write_text
        pop {r4, r5, r6, pc}

finish:
        ldr r0, =all_done
        bl write_text
        mov r0, #0x18
        ldr r1, =0x20026
        svc 0x123456
        b finish

/* int putchar(int c), as the programs call it: the argument is on the stack. */
        .globl putchar
putchar:
        push {r4, lr}
        ldr r1, =character
        ldr r0, [sp, #8]
        strb r0, [r1]
        mov r0, #3
        svc 0x123456
        ldr r0, [sp, #8]
        pop {r4, pc}

        .data
begins: .asciz "\n@begin\n"
crashed: .asciz "\n@crashed"
spoilt: .asciz "\n@spoilt a register"
lost_stack: .asciz "\n@lost the stack"
result: .ascii "\n@result "
digits: .asciz "00000000\n"
all_done: .asciz "\n@end\n"
character: .byte 0
        .align 2
running: .word 0
        .ltorg
        .globl table
