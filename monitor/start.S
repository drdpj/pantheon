/* The start of the monitor's image: its header. calls.h says what it has. The monitor is never
   interrupted. It only waits. */
        .section .header, "ax"
        .long 0x786F4250, start, 0, stack_top, image_data, image_end, 0

        .globl start
#ifdef __i386__
start:  call monitor_main
#else
start:  bl monitor_main
#endif

        .bss
        .balign 16
        .space 16384
stack_top:
