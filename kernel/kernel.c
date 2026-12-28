/* Starts the kernel. boot.S has started the processor, with pages. */
#include "desktop.h"
#include "../../decompile/x86/pc.h"

/* The parts of the boot loader's information that are used here (Multiboot 1). */
struct boot_information {
    uint32_t flags; /* which of the others are there */
    uint32_t lower_memory;
    uint32_t upper_memory; /* KB, from 1 MB up */
    uint32_t device;
    uint32_t command; /* a physical address */
};

enum {
    HAS_MEMORY = 1u << 0,
    HAS_COMMAND = 1u << 2,
    KILOBYTE = 1024,
    MEGABYTE = 1024 * KILOBYTE,
    USUAL_MEMORY = 64 * MEGABYTE, /* if the loader doesn't say */
};

/* NOLINTNEXTLINE(misc-use-internal-linkage) */
_Noreturn void kernel_main(const struct boot_information *information);

/* Copies the options, as the loader can have put them in memory that boxes will get. */
static void copy_options(char *options, const struct boot_information *information)
{
    const char *from = (const char *)(uintptr_t)(information->command + KERNEL_BASE);

    options[0] = 0;
    if ((information->flags & HAS_COMMAND) == 0) {
        return;
    }
    for (uint32_t i = 0; i < OPTIONS_SIZE - 1 && from[i]; i++) {
        options[i] = from[i];
        options[i + 1] = 0;
    }
}

/* boot.S calls this. */
void kernel_main(const struct boot_information *information)
{
    char options[OPTIONS_SIZE];
    uint32_t size = USUAL_MEMORY;

    if ((information->flags & HAS_MEMORY) != 0) {
        size = information->upper_memory < MOST_MEMORY / KILOBYTE
                   ? MEGABYTE + (information->upper_memory * KILOBYTE)
                   : MOST_MEMORY;
    }
    copy_options(options, information);
    serial_start();
    boot_load_tables();
    memory_start(size);
    if (!screen_start()) {
        log_panic("no video chip that this can use", 0);
    }
    interrupts_begin();
    box_start_all(options);
    window_choose_box(&boxes[0]);
    schedule_go_on();
}
