/* The start of the image: its header. calls.h says what it has. The program is never
   interrupted. It only waits. */
        .section .header, "ax"
        .long 0x786F4250, start, 0, stack_top, image_data, image_end, 0

        .globl start
start:  call paint_main

        .bss
        .balign 16
        .space 16384
stack_top:
