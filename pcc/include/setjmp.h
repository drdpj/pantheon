/* Leaving several functions at once. library/setjmp.S says what a jmp_buf has. */
#ifndef _SETJMP_H
#define _SETJMP_H
typedef int jmp_buf[6];
int setjmp(jmp_buf) __asm__("_pcc_setjmp");
void longjmp(jmp_buf, int) __asm__("_pcc_longjmp");
#endif
