/* The nearest whole number, for the mathematical functions. The even one of two. They use GCC's name
   for this on anything but a 32016, and pcc doesn't know it. */
        .text

/* int __builtin_lrint(double) */
        .globl __builtin_lrint
__builtin_lrint:
        fldl 4(%esp)
        subl $4, %esp
        fistpl (%esp)
        popl %eax
        ret
