/* setjmp and longjmp for x86. The system's own are for Acorn's compiler, which keeps nothing in
   registers for them. pcc keeps variables in EBX, ESI and EDI, so these save them too. */
        .text

/* int setjmp(jmp_buf place) */
        .globl _pcc_setjmp
_pcc_setjmp:
        movl 4(%esp), %eax
        movl (%esp), %edx
        movl %ebx, (%eax)
        movl %esi, 4(%eax)
        movl %edi, 8(%eax)
        movl %ebp, 12(%eax)
        leal 4(%esp), %ecx              /* as it will be after the return */
        movl %ecx, 16(%eax)
        movl %edx, 20(%eax)
        xorl %eax, %eax
        ret

/* void longjmp(jmp_buf place, int result): a result of 0 becomes 1 */
        .globl _pcc_longjmp
_pcc_longjmp:
        movl 4(%esp), %edx
        movl 8(%esp), %eax
        testl %eax, %eax
        jnz 1f
        incl %eax
1:      movl (%edx), %ebx
        movl 4(%edx), %esi
        movl 8(%edx), %edi
        movl 12(%edx), %ebp
        movl 16(%edx), %esp
        jmp *20(%edx)
