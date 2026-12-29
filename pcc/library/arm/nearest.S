/* The nearest whole number, for ARM: see ../x86/nearest.S, and ./setjmp.S for why these are
   words. */
        .text

/* int __builtin_lrint(double) */
        .globl __builtin_lrint
__builtin_lrint:
        .long 0xE59D2000                /* ldr r2, [sp] */
        .long 0xE59D3004                /* ldr r3, [sp, #4] */
        .long 0xEC432B10                /* vmov d0, r2, r3 */
        .long 0xEEBD0B40                /* vcvtr.s32.f64 s0, d0 */
        .long 0xEE100A10                /* vmov r0, s0 */
        .long 0xE12FFF1E                /* bx lr */
