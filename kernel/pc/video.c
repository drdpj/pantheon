/* The video chip that QEMU, Bochs and VirtualBox have, with dots of any colour. The
   port's x86/picture.c uses the same chip with 640 by 512. */
#include "../kernel.h"
#include "../../../decompile/x86/pc.h"

/* The chip's registers. The first port takes a register's number, and the next one its value. */
enum {
    INDEX_PORT = 0x1CE,
    DATA_PORT = 0x1CF,
    IDENTITY = 0,
    WIDTH = 1,
    HEIGHT = 2,
    BITS = 3,
    ENABLE = 4,
    FIRST_IDENTITY = 0xB0C2, /* the first with 32 bits for a dot, at an address of its own */
    LAST_IDENTITY = 0xB0CF,
    ENABLED = 0x01,
    ALL_MEMORY = 0x40, /* in one piece, not through a window */
};

/* The bus that says where the chip's memory is. */
enum {
    PCI_ADDRESS = 0xCF8,
    PCI_DATA = 0xCFC,
    DEVICE_COUNT = 32,
    IDENTITY_REGISTER = 0x00,
    CLASS_REGISTER = 0x08,
    MEMORY_REGISTER = 0x10,
    CLASS_VIDEO = 0x03,
};

static void outw(uint16_t port, uint16_t value)
{
    __asm__ volatile("outw %0, %1" : : "a"(value), "Nd"(port));
}

static uint16_t inw(uint16_t port)
{
    uint16_t value;

    __asm__ volatile("inw %1, %0" : "=a"(value) : "Nd"(port));
    return value;
}

static void write_register(uint16_t number, uint16_t value)
{
    outw(INDEX_PORT, number);
    outw(DATA_PORT, value);
}

static bool has_chip(void)
{
    outw(INDEX_PORT, IDENTITY);
    const uint16_t identity = inw(DATA_PORT);

    return identity >= FIRST_IDENTITY && identity <= LAST_IDENTITY;
}

static uint32_t read_bus(uint32_t device, uint32_t number)
{
    const uint32_t enable = 1u << 31;
    uint32_t value = enable | device << 11 | number;

    __asm__ volatile("outl %0, %1" : : "a"(value), "Nd"((uint16_t)PCI_ADDRESS));
    __asm__ volatile("inl %1, %0" : "=a"(value) : "Nd"((uint16_t)PCI_DATA));
    return value;
}

/* The address of the chip's memory, or 0. */
static uint32_t find_memory(void)
{
    for (uint32_t device = 0; device < DEVICE_COUNT; device++) {
        if (read_bus(device, IDENTITY_REGISTER) != UINT32_MAX &&
            read_bus(device, CLASS_REGISTER) >> 24 == CLASS_VIDEO) {
            return read_bus(device, MEMORY_REGISTER) & ~(uint32_t)0xF;
        }
    }
    return 0;
}

uint32_t *video_start(void)
{
    const uint32_t memory = has_chip() ? find_memory() : 0;

    if (memory == 0) {
        return 0;
    }
    start_map_screen(memory);
    write_register(ENABLE, 0);
    write_register(WIDTH, SCREEN_WIDTH);
    write_register(HEIGHT, SCREEN_HEIGHT);
    write_register(BITS, 32);
    write_register(ENABLE, ENABLED | ALL_MEMORY);
    return (uint32_t *)(uintptr_t)SCREEN_BASE;
}
