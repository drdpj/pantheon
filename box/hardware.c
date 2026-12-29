/* The hardware layer for a box: decompile/hardware/hardware.h, by way of the kernel. The discs are
   in discs.c, and the keyboard and exceptions are the port's own. */
#include "box.h"
#include "machine.h"
#include "../../decompile/native/run.h"
#include "../shared/ask.h"

/* Panos's memory begins at address 0, as on a PC with nothing else. */
uint8_t *Machine_Base;
const char hardware_name[] = "Pantheon";

/* ---- The picture ---- */

/* Where Panos draws its screen, or null while nobody wants to see one. */
uint8_t *hardware_picture(void)
{
    return screen_is_shown() ? (uint8_t *)(uintptr_t)BOX_PICTURE : 0;
}

void hardware_set_colour(uint8_t number, uint8_t red, uint8_t green, uint8_t blue)
{
    shared_page()->colours[number] = (uint32_t)red << 16 | (uint32_t)green << 8 | blue;
}

/* ---- The copy of the text ---- */

/* A cell is a character, and its colours in the high byte. */
void hardware_set_cell(uint32_t x, uint32_t y, struct cell cell)
{
    const uint32_t colours = (uint32_t)(cell.behind % 8) << 4 | (cell.colour % 8);

    screen_is_wanted();
    shared_page()->cells[(y * HARDWARE_COLUMNS) + x] = (uint16_t)(colours << 8 | cell.c);
}

struct cell hardware_get_cell(uint32_t x, uint32_t y)
{
    const uint16_t bits = shared_page()->cells[(y * HARDWARE_COLUMNS) + x];
    const struct cell cell = {
        .c = (uint8_t)bits,
        .colour = bits >> 8 & 7,
        .behind = bits >> 12 & 7,
    };

    return cell;
}

void hardware_place_cursor(uint32_t x, uint32_t y)
{
    shared_page()->cursor_x = x;
    shared_page()->cursor_y = y;
}

/* These are only for a screen of characters. */
void hardware_set_rows(uint32_t rows)
{
    (void)rows;
}

void hardware_show_cursor(bool on)
{
    (void)on;
}

void hardware_define_character(uint8_t c, const uint8_t *shape)
{
    (void)c;
    (void)shape;
}

/* ---- The log ---- */

/* The kernel writes whole lines, so that those of two boxes aren't mixed. */
void hardware_log(uint8_t c)
{
    static char line[HARDWARE_COLUMNS];
    static uint32_t length;
    const bool is_end = c == '\n';

    if (c >= ' ') {
        line[length] = (char)c;
        length++;
    }
    if ((is_end && length != 0) || length == sizeof line) {
        (void)ask(CALL_LOG, address_of(line), length, 0, 0);
        length = 0;
    }
}

/* ---- The printer and the serial port: a box has none ---- */

void hardware_print(uint8_t c)
{
    (void)c;
}

void hardware_serial_start(uint32_t speed)
{
    (void)speed;
}

void hardware_serial_write(uint8_t c)
{
    (void)c;
}

/* The type is hardware.h's. NOLINTNEXTLINE(readability-non-const-parameter) */
bool hardware_serial_read(uint8_t *c)
{
    (void)c;
    return false;
}

/* ---- Sound and time ---- */

void hardware_play(uint32_t frequency)
{
    (void)ask(CALL_PLAY, frequency, 0, 0, 0);
}

uint32_t hardware_ticks(void)
{
    return shared_page()->ticks;
}

void hardware_read_date(struct date *date)
{
    struct calls_date now = {0};

    (void)ask(CALL_DATE, address_of(&now), 0, 0, 0);
    date->year = now.year;
    date->month = now.month;
    date->day = now.day;
    date->hour = now.hour;
    date->minute = now.minute;
    date->second = now.second;
}

/* ---- Interrupts ---- */

/* The compiler must not move anything past these two. */
void hardware_hold_interrupts(void)
{
    shared_page()->allowed = 0;
    __asm__ volatile("" : : : "memory");
}

/* If the kernel wanted to interrupt the box meanwhile, it can do so now. */
void hardware_allow_interrupts(void)
{
    struct shared *shared = shared_page();

    __asm__ volatile("" : : : "memory");
    shared->allowed = 1;
    if (shared->is_held != 0) {
        shared->is_held = 0;
        (void)ask(CALL_DELIVER, 0, 0, 0, 0);
    }
}

void hardware_wait(void)
{
    (void)ask(CALL_WAIT, 0, 0, 0, 0);
}

/* ---- Programs ---- */

/* build.py has the port's own called something else. That does what only a kernel may on ARM. */
void start_sync(const void *code, uint32_t size)
{
    (void)ask(CALL_CODE, address_of(code), size, 0, 0);
}

/* ---- Stopping ---- */

_Noreturn void hardware_stop(void)
{
    for (;;) {
        (void)ask(CALL_STOP, 0, 0, 0, 0);
    }
}

/* Divides by 0. An ARM processor doesn't mind that, so there this is what the port's exceptions.c
   takes for it. */
void hardware_fail(void)
{
#ifdef __i386__
    uint32_t result = 1;

    __asm__ volatile("xorl %%edx, %%edx; divl %%edx" : "+a"(result) : : "edx", "cc");
#else
    __asm__ volatile("udf #6");
#endif
}
