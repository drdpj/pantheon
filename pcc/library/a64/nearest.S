/* The nearest whole number, for AArch64: see ../x86/nearest.S, and ./setjmp.S for why these are
   words. */
        .text

/* int __builtin_lrint(double) */
        .globl __builtin_lrint
__builtin_lrint:
        .long 0xFD4003E0                /* ldr d0, [sp] */
        .long 0x1E67C000                /* frinti d0, d0 */
        .long 0x1E780000                /* fcvtzs w0, d0 */
        .long 0xD65F03C0                /* ret */
