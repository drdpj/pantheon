/* The image of a program for a box. calls.h has its header, which start.S makes. */
SECTIONS {
    . = 0x1000000;
    .text : { *(.header) *(.text*) *(.rdata*) *(.rodata*) . = ALIGN(4096); }
    .data : { image_data = .; *(.data*) . = ALIGN(4096); image_end = .; }
    .bss : { *(.bss*) *(COMMON) . = ALIGN(16); }
    /DISCARD/ : { *(.ARM.*) *(.eh_frame*) *(.comment*) *(.note*) *(.idata*) *(.reloc*) }
}
