/* Starts the PC, and has the entries for interrupts. The loader must follow Multiboot 1, as QEMU
   and GRUB do.

   The kernel is loaded at 1 MB, but its addresses are from KERNEL_BASE up. Until the processor uses
   pages, every address here has PHYSICAL taken from it. */
        .set PHYSICAL, 0xC0000000
        .set DIRECTORY_FLAGS, 0x83      /* 4 MB, can be written, there */
        .set KERNEL_CODE, 0x08
        .set KERNEL_DATA, 0x10
        .set USER_DATA, 0x23
        .set TASK, 0x28

        .section .boot, "ax"
        .code32
header: .long 0x1BADB002, 0x00010003, -(0x1BADB002 + 0x00010003)
        .long header - PHYSICAL, kernel_start - PHYSICAL, kernel_data_end - PHYSICAL
        .long kernel_end - PHYSICAL, start - PHYSICAL

        .globl start
start:  cli
        cld
        movl $(kernel_data_end - PHYSICAL), %edi
        movl $(kernel_end - PHYSICAL), %ecx
        subl %edi, %ecx
        xorl %eax, %eax
        rep stosb

/* The first 512 MB appear twice: where they are, for as long as this needs it, and at the base. */
        movl $(boot_directory - PHYSICAL), %edi
        movl $DIRECTORY_FLAGS, %eax
        movl $128, %ecx
1:      movl %eax, (%edi)
        movl %eax, 3072(%edi)
        addl $4, %edi
        addl $0x400000, %eax
        loop 1b
        movl %cr4, %eax
        orl $0x10, %eax                 /* pages of 4 MB */
        movl %eax, %cr4
        movl $(boot_directory - PHYSICAL), %eax
        movl %eax, %cr3
        movl %cr0, %eax
        andl $0xFFFFFFF3, %eax          /* there is an x87, */
        orl $0x80010022, %eax           /* which reports its own errors; and pages, for us too */
        movl %eax, %cr0
        movl $2f, %eax
        jmp *%eax

2:      movl $boot_stack_top, %esp
        addl $PHYSICAL, %ebx
        pushl %ebx                      /* the boot information */
        call kernel_main
3:      hlt
        jmp 3b

/* void boot_load_tables(void): the segments, and where the stack is when a box is interrupted */
        .globl boot_load_tables
boot_load_tables:
        movl $task, %eax
        movw %ax, task_descriptor + 2
        shrl $16, %eax
        movb %al, task_descriptor + 4
        movb %ah, task_descriptor + 7
        lgdt descriptors_pointer
        ljmp $KERNEL_CODE, $1f
1:      movw $KERNEL_DATA, %ax
        movw %ax, %ss
        movw $USER_DATA, %ax            /* these are the same for the kernel as for a box */
        movw %ax, %ds
        movw %ax, %es
        movw %ax, %fs
        movw %ax, %gs
        movw $TASK, %ax
        ltr %ax
        ret

/* Entries for the processor's exceptions, the 16 hardware interrupts, and calls. The processor
   puts an error code on the stack for some, so the others get a 0. */
        .altmacro
        .macro entry n
entry\n:
        .if !((\n == 8) || ((\n >= 10) && (\n <= 14)) || (\n == 17) || (\n == 21) || (\n == 29) || (\n == 30))
        pushl $0
        .endif
        pushl $\n
        jmp common
        .endm
        .macro address n
        .long entry\n
        .endm
        .text
        .set i, 0
        .rept 48
        entry %i
        .set i, i+1
        .endr
call_entry:
        pushl $0
        pushl $0x80
common: pushal
        cld
        movw $USER_DATA, %ax            /* a box can have changed these */
        movw %ax, %ds
        movw %ax, %es
        pushl %esp
        call interrupts_happened
        addl $4, %esp                   /* it only returns if the kernel was interrupted */
        popal
        addl $8, %esp
        iret

/* void boot_resume(const struct registers *) */
        .globl boot_resume
boot_resume:
        movl 4(%esp), %esp
        popal
        addl $8, %esp
        iret

        .section .rdata, "dr"
        .balign 8
        .globl boot_entries
boot_entries:
        .set i, 0
        .rept 48
        address %i
        .set i, i+1
        .endr
        .long call_entry

        .data
        .balign 8
descriptors:
        .quad 0
        .quad 0x00CF9A000000FFFF        /* the kernel's code */
        .quad 0x00CF92000000FFFF        /* and data */
        .quad 0x00CFFA000000FFFF        /* a box's code */
        .quad 0x00CFF2000000FFFF        /* and data */
task_descriptor:
        .quad 0x0000890000000067
descriptors_pointer:
        .word . - descriptors - 1
        .long descriptors
/* Only two words of this matter: the kernel's stack. The last says that a box can use no ports. */
        .balign 8
task:   .long 0, boot_stack_top, KERNEL_DATA
        .space 88
        .word 0, 104

        .bss
        .balign 4096
        .globl boot_directory
boot_directory:
        .space 4096
        .space 32768
        .globl boot_stack_top
boot_stack_top:
