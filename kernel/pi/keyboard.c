/* A USB keyboard, which must be plugged in when the Pi starts. The rest of the kernel, and the
   boxes, know a PC's keyboard, so this makes the codes that one of those would send. */
#include "../kernel.h"
#include "../../../decompile/pi/pi.h"
#include "../../../decompile/pi/usb.h"

/* What the keyboard says: which of 8 keys such as Shift are down, a byte that isn't used, and the
   numbers of up to 6 others. */
enum {
    REPORT_SIZE = 8,
    FIRST_KEY = 2,
    LEAST_KEY = 4, /* smaller numbers mean no key, or too many at once */
};

/* A PC's codes, set 1. */
enum {
    RELEASED = 0x80,
    EXTENDED = 0xE0, /* a code that comes before that of some keys */
    LONG = 0x80,     /* in the tables here: this is one of those */
};

enum {
    REPEAT_AFTER = 32, /* ticks */
    REPEAT_EVERY = 8,
};

/* The codes of the keys from number 4. */
static const uint8_t codes[] = {
    0x1E,        0x30,        0x2E,        0x20,        0x12,        0x21,        /* A to F */
    0x22,        0x23,        0x17,        0x24,        0x25,        0x26,        /* to L */
    0x32,        0x31,        0x18,        0x19,        0x10,        0x13,        /* to R */
    0x1F,        0x14,        0x16,        0x2F,        0x11,        0x2D,        /* to X */
    0x15,        0x2C,        0x02,        0x03,        0x04,        0x05,        /* Y Z 1 to 4 */
    0x06,        0x07,        0x08,        0x09,        0x0A,        0x0B,        /* to 0 */
    0x1C,        0x01,        0x0E,        0x0F,        0x39,        0x0C,        /* Return to - */
    0x0D,        0x1A,        0x1B,        0x2B,        0x2B,        0x27,        /* = [ ] \ # ; */
    0x28,        0x29,        0x33,        0x34,        0x35,        0x3A,        /* to Caps Lock */
    0x3B,        0x3C,        0x3D,        0x3E,        0x3F,        0x40,        /* F1 to F6 */
    0x41,        0x42,        0x43,        0x44,        0x57,        0x58,        /* to F12 */
    LONG | 0x37, 0x46,        0,           LONG | 0x52, LONG | 0x47, LONG | 0x49, /* to Page Up */
    LONG | 0x53, LONG | 0x4F, LONG | 0x51, LONG | 0x4D, LONG | 0x4B, LONG | 0x50, /* to down */
    LONG | 0x48, 0x45,        LONG | 0x35, 0x37,        0x4A,        0x4E,        /* up, pad to + */
    LONG | 0x1C, 0x4F,        0x50,        0x51,        0x4B,        0x4C,        /* to pad 5 */
    0x4D,        0x47,        0x48,        0x49,        0x52,        0x53,        /* to pad . */
    0x56,                                                                         /* left of Z */
};

/* Ctrl, Shift, Alt and the one with a logo, on the left and then on the right. */
static const uint8_t held_codes[] = {
    0x1D, 0x2A, 0x38, LONG | 0x5B, LONG | 0x1D, 0x36, LONG | 0x38, LONG | 0x5C,
};

static struct usb_input *keyboard; /* or null */
static uint8_t repeating;          /* the code of a key, or 0 */
static uint32_t repeat_in;

static void send(uint8_t code, bool is_down)
{
    if (code == 0) {
        return;
    }
    if ((code & LONG) != 0) {
        front_key(EXTENDED);
    }
    front_key((uint8_t)((code & ~(uint32_t)LONG) | (is_down ? 0u : (uint32_t)RELEASED)));
}

static uint8_t code_of(uint8_t key)
{
    return key >= LEAST_KEY && key < LEAST_KEY + sizeof codes ? codes[key - LEAST_KEY] : 0;
}

static bool has_key(const uint8_t *report, uint8_t key)
{
    for (uint32_t i = FIRST_KEY; i < REPORT_SIZE; i++) {
        if (report[i] == key) {
            return true;
        }
    }
    return false;
}

/* Sends the keys that are in one report and not in the other. */
static void send_changes(const uint8_t *these, const uint8_t *those, bool are_down)
{
    for (uint32_t i = 0; i < sizeof held_codes; i++) {
        if ((these[0] & ~those[0] & 1u << i) != 0) {
            send(held_codes[i], are_down);
        }
    }
    for (uint32_t i = FIRST_KEY; i < REPORT_SIZE; i++) {
        const uint8_t code = code_of(these[i]);

        if (code == 0 || has_key(those, these[i])) {
            continue;
        }
        send(code, are_down);
        if (are_down) {
            repeating = code;
            repeat_in = REPEAT_AFTER;
        } else if (code == repeating) {
            repeating = 0;
        }
    }
}

/* A PC's keyboard repeats the last key by itself, while it is down. */
static void repeat(void)
{
    if (repeating == 0) {
        return;
    }
    repeat_in--;
    if (repeat_in == 0) {
        send(repeating, true);
        repeat_in = REPEAT_EVERY;
    }
}

/* Asks which keys are down now, as the port's keyboard.c does. */
static bool ask_report(uint8_t *report)
{
    const struct usb_request request = {
        .type = USB_TO_US | USB_OF_CLASS | USB_ABOUT_INTERFACE,
        .request = 1,
        .value = 0x100,
        .index = (uint16_t)keyboard->interface,
        .length = REPORT_SIZE,
    };

    return usb_control(keyboard->device, &request, report);
}

static void use_report(const uint8_t *report)
{
    enum {
        TOO_MANY = 1, /* the number of every key, when it can't tell which are down */
    };

    static uint8_t last[REPORT_SIZE];

    if (report[FIRST_KEY] == TOO_MANY) {
        return;
    }
    send_changes(last, report, false);
    send_changes(report, last, true);
    copy_bytes(last, report, sizeof last);
}

/* The keyboard has a report for each change, so even a very short one isn't missed. If a fast hub
   passes them on, as in a Pi 3, the moment matters, and a report that is lost could leave a key
   down. So then this asks for what is down now. */
void keys_tick(void)
{
    enum {
        MOST_AT_ONCE = 8,
    };

    uint8_t report[USB_LONGEST_REPORT];

    if (!keyboard) {
        return;
    }
    if (keyboard->device->is_passed_on) {
        if (ask_report(report)) {
            use_report(report);
        }
    } else {
        for (uint32_t i = 0; i < MOST_AT_ONCE && usb_poll(keyboard, report) >= REPORT_SIZE; i++) {
            use_report(report);
        }
    }
    repeat();
}

/* Uses the first keyboard, and has it send simple reports. */
void keys_begin(struct usb_input *input)
{
    enum {
        SET_PROTOCOL = 0x0B,
        SET_IDLE = 0x0A,
    };
    struct usb_request request = {
        .type = USB_OF_CLASS | USB_ABOUT_INTERFACE,
        .request = SET_PROTOCOL,
        .index = (uint16_t)input->interface,
    };

    if (keyboard) {
        return;
    }
    (void)usb_control(input->device, &request, 0);
    request.request = SET_IDLE;
    (void)usb_control(input->device, &request, 0);
    keyboard = input;
}
