SECTIONS {
    . = 0xC0100000;
    kernel_start = .;
    .text : {
        *(.boot) *(.text*) *(.rdata*) *(.rodata*) *(.data*)
        . = ALIGN(4096);
        *(.images*)
        . = ALIGN(4096);
        kernel_data_end = .;
    }
    .bss : { *(.bss*) *(COMMON) . = ALIGN(4096); kernel_end = .; }
    /DISCARD/ : { *(.eh_frame*) *(.comment*) *(.note*) *(.idata*) *(.reloc*) }
}
