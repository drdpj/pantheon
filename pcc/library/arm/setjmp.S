/* setjmp and longjmp for ARM: see ../x86/setjmp.S. These are the same registers, by the names that
   they have there, and the place to go back to.

   asarm reads instructions of x86. So these are words, with what they are beside them. */
        .text

/* int setjmp(jmp_buf place) */
        .globl _pcc_setjmp
_pcc_setjmp:
        .long 0xE59D3000                /* ldr r3, [sp] */
        .long 0xE8836870                /* stm r3, {r4, r5, r6, r11, sp, lr} */
        .long 0xE3A00000                /* mov r0, #0 */
        .long 0xE12FFF1E                /* bx lr */

/* void longjmp(jmp_buf place, int result): a result of 0 becomes 1 */
        .globl _pcc_longjmp
_pcc_longjmp:
        .long 0xE59D3000                /* ldr r3, [sp] */
        .long 0xE59D0004                /* ldr r0, [sp, #4] */
        .long 0xE3500000                /* cmp r0, #0 */
        .long 0x03A00001                /* moveq r0, #1 */
        .long 0xE8936870                /* ldm r3, {r4, r5, r6, r11, sp, lr} */
        .long 0xE12FFF1E                /* bx lr */
