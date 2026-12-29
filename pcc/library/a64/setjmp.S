/* setjmp and longjmp for AArch64: see ../x86/setjmp.S. These are the same registers, by the names
   that they have there, and the place to go back to. Addresses fit in a word.

   asa64 reads instructions of x86. So these are words, with what they are beside them. */
        .text

/* int setjmp(jmp_buf place) */
        .globl _pcc_setjmp
_pcc_setjmp:
        .long 0xB94003E9                /* ldr w9, [sp] */
        .long 0x29005133                /* stp w19, w20, [x9] */
        .long 0x29017535                /* stp w21, w29, [x9, #8] */
        .long 0x910003EA                /* mov x10, sp */
        .long 0x2902792A                /* stp w10, w30, [x9, #16] */
        .long 0x52800000                /* mov w0, #0 */
        .long 0xD65F03C0                /* ret */

/* void longjmp(jmp_buf place, int result): a result of 0 becomes 1 */
        .globl _pcc_longjmp
_pcc_longjmp:
        .long 0xB94003E9                /* ldr w9, [sp] */
        .long 0xB94007E0                /* ldr w0, [sp, #4] */
        .long 0x7100001F                /* cmp w0, #0 */
        .long 0x1A9F1400                /* csinc w0, w0, wzr, ne */
        .long 0x29405133                /* ldp w19, w20, [x9] */
        .long 0x29417535                /* ldp w21, w29, [x9, #8] */
        .long 0x2942792A                /* ldp w10, w30, [x9, #16] */
        .long 0x9100015F                /* mov sp, x10 */
        .long 0xD65F03C0                /* ret */
