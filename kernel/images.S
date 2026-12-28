/* The programs that boxes run. Their pages are used as they are here, so they begin on a page. */
        .section .images, "dr"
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
