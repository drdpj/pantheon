/* The first serial port. Each box's lines go to it, with the number of the box in front, and so do
   the kernel's own troubles. */
#include "kernel.h"
#include "../../decompile/x86/pc.h"

void log_text(const char *text)
{
    for (; *text; text++) {
        hardware_log((uint8_t)*text);
    }
}

void log_number(uint32_t number)
{
    static const char digits[] = "0123456789ABCDEF";

    log_text(" 16_");
    for (int shift = 28; shift >= 0; shift -= 4) {
        hardware_log((uint8_t)digits[number >> shift & 15]);
    }
    hardware_log('\n');
}

void log_line(const struct box *box, const char *text, uint32_t length)
{
    hardware_log((uint8_t)('1' + (box - boxes)));
    log_text("| ");
    for (uint32_t i = 0; i < length; i++) {
        hardware_log((uint8_t)text[i]);
    }
    hardware_log('\n');
}

void log_panic(const char *text, uint32_t number)
{
    log_text("kernel: ");
    log_text(text);
    log_number(number);
    for (;;) {
        __asm__ volatile("cli; hlt");
    }
}
