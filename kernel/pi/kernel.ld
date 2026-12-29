/* build.py says where a Pi loads the kernel, and where its memory appears, as the two kinds of code
   differ. */
SECTIONS {
    . = kernel_base + load_address;
    .text : AT(load_address) { *(.boot) *(.text*) *(.rodata*) *(.data*) . = ALIGN(4096); *(.images*) . = ALIGN(4096); }
    .bss : { bss_start = .; *(.bss*) *(COMMON) . = ALIGN(4096); kernel_end = .; }
    start_address = start - kernel_base;
    ASSERT(kernel_end - kernel_base < 0x7000000, "the kernel is too large for what the boot files map")
    /DISCARD/ : { *(.ARM.*) *(.eh_frame*) *(.comment*) *(.note*) }
}
