/* The mouse. An ordinary PS/2 one says how far it has moved, in three bytes.

   QEMU and VMware can also say where the pointer of the computer outside is. That is better, as
   that pointer then needn't be caught in the machine's window. It still sends the three bytes, but
   only to say that there is something to ask for. */
#include "../desktop.h"

enum {
    MOUSE_USUAL = 0xF6, /* commands for the mouse */
    MOUSE_SEND = 0xF4,
    PACKET_SIZE = 3,
    PACKET_FIRST = 0x08, /* always set in the first byte of a packet */
    PACKET_LEFTWARDS = 0x10,
    PACKET_DOWNWARDS = 0x20,
    PACKET_BUTTONS = 0x07, /* in the order of enum window_buttons */
};

/* The other way, through a port that isn't really there. */
enum {
    OUTSIDE_PORT = 0x5658,
    OUTSIDE_MAGIC = 0x564D5868,
    ASK_VERSION = 10,
    ASK_DATA = 39,
    ASK_STATUS = 40,
    ASK_COMMAND = 41,
    COMMAND_READ_ID = 0x45414552,
    COMMAND_USE_PLACES = 0x53424152,
    COUNT_BITS = 0xFFFF, /* of the status: how many words there are */
    STATUS_BROKEN = 0xFFFF0000,
    WORDS_IN_PLACE = 4,
    PLACES = 0x10000, /* across the whole screen, and also down */
    LEFT_BUTTON = 0x20,
    RIGHT_BUTTON = 0x10,
    MIDDLE_BUTTON = 0x08,
};

struct answer {
    uint32_t a;
    uint32_t b;
    uint32_t c;
    uint32_t d;
};

static bool has_outside;

static struct answer ask_outside(uint32_t command, uint32_t argument)
{
    struct answer is;

    __asm__ volatile("inl %%dx, %%eax"
                     : "=a"(is.a), "=b"(is.b), "=c"(is.c), "=d"(is.d)
                     : "a"(OUTSIDE_MAGIC), "b"(argument), "c"(command), "d"(OUTSIDE_PORT));
    return is;
}

/* On a real PC there is nothing at the port, and the answer isn't the magic number. */
static bool start_outside(void)
{
    if (ask_outside(ASK_VERSION, ~0u).b != OUTSIDE_MAGIC) {
        return false;
    }
    (void)ask_outside(ASK_COMMAND, COMMAND_READ_ID);
    if ((ask_outside(ASK_STATUS, 0).a & COUNT_BITS) == 0) {
        return false;
    }
    (void)ask_outside(ASK_DATA, 1);
    (void)ask_outside(ASK_COMMAND, COMMAND_USE_PLACES);
    return true;
}

static void take_places(void)
{
    uint32_t status = ask_outside(ASK_STATUS, 0).a;

    while ((status & STATUS_BROKEN) != STATUS_BROKEN && (status & COUNT_BITS) >= WORDS_IN_PLACE) {
        const struct answer is = ask_outside(ASK_DATA, WORDS_IN_PLACE);
        const uint32_t buttons = ((is.a & LEFT_BUTTON) != 0 ? WINDOW_LEFT : 0u) |
                                 ((is.a & RIGHT_BUTTON) != 0 ? WINDOW_RIGHT : 0u) |
                                 ((is.a & MIDDLE_BUTTON) != 0 ? WINDOW_MIDDLE : 0u);

        pointer_set((int32_t)((is.b & COUNT_BITS) * SCREEN_WIDTH / PLACES),
                    (int32_t)((is.c & COUNT_BITS) * SCREEN_HEIGHT / PLACES), buttons);
        status = ask_outside(ASK_STATUS, 0).a;
    }
}

/* ---- Ordinary mice ---- */

/* The numbers have 9 bits, one of which is in the first byte. Up is more than 0. */
static void use_packet(const uint8_t *packet)
{
    const int32_t across = packet[1] - ((packet[0] & PACKET_LEFTWARDS) != 0 ? 256 : 0);
    const int32_t up = packet[2] - ((packet[0] & PACKET_DOWNWARDS) != 0 ? 256 : 0);

    pointer_move(across, -up, packet[0] & PACKET_BUTTONS);
}

void mouse_byte(uint8_t byte)
{
    static uint8_t packet[PACKET_SIZE];
    static uint32_t count;

    if (count == 0 && (byte & PACKET_FIRST) == 0) {
        return; /* a byte was lost, so wait for the next packet */
    }
    packet[count] = byte;
    count++;
    if (count < PACKET_SIZE) {
        return;
    }
    count = 0;
    if (has_outside) {
        take_places();
    } else {
        use_packet(packet);
    }
}

void mouse_start(void)
{
    (void)keyboard_ask_mouse(MOUSE_USUAL);
    (void)keyboard_ask_mouse(MOUSE_SEND);
    has_outside = start_outside();
}
