/* The programs that boxes run. Their pages are used as they are here, so they begin on a page. */
#ifdef __ELF__
        .section .images, "a"
#else
        .section .images, "dr"
#endif
        .balign 4096
        .globl image_panos
image_panos:
        .incbin "panos.bin"
        .balign 4096
        .globl image_monitor
image_monitor:
        .incbin "monitor.bin"
        .balign 4096
        .globl image_paint
image_paint:
        .incbin "paint.bin"
        .balign 4096
        .globl image_desk
image_desk:
        .incbin "desk.bin"
        .balign 4096
