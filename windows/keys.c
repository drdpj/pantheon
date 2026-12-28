/* What the keys of a PC with the UK layout type. The kernel only says which key it was, so another
   layout needs another table here and nothing in the kernel. */
#include "keys.h"

enum {
    KEY_ENTER = 0x1C,
    KEY_CONTROL = 0x1D,
    KEY_LEFT_SHIFT = 0x2A,
    KEY_SLASH = 0x35,
    KEY_RIGHT_SHIFT = 0x36,
    KEY_CAPS_LOCK = 0x3A,
    KEY_BESIDE_LEFT_SHIFT = 0x56,
    ON_ANOTHER_PART = 0x80, /* for the keys that came later, such as the right-hand Ctrl */
    POUND = 0xA3,
    DELETE = 0x7F,
};

/* 0 means that the key has no character. '`' with Shift is another sign, not here. */
static const char plain[] = "\0\033"
                            "1234567890-=\b"
                            "\tqwertyuiop[]\r"
                            "\0asdfghjkl;'`"
                            "\0#zxcvbnm,./\0"
                            "*\0 ";
static const char shifted[] = "\0\033"
                              "!\"\0$%^&*()_+\b"
                              "\tQWERTYUIOP{}\r"
                              "\0ASDFGHJKL:@\0"
                              "\0~ZXCVBNM<>?\0"
                              "*\0 ";

enum {
    KEY_3 = 0x04, /* with Shift it is a pound sign, which isn't ASCII */
};

static uint32_t modifiers;
static bool capitals;

/* A program that has lost the keyboard doesn't hear that Shift was let go. */
static void set_modifier(uint32_t modifier, bool is_down)
{
    modifiers = is_down ? modifiers | modifier : modifiers & ~modifier;
}

static bool is_letter(uint32_t c)
{
    return (c >= 'a' && c <= 'z') || (c >= 'A' && c <= 'Z');
}

static uint32_t character_of(uint32_t code)
{
    const bool shift = (modifiers & WINDOW_SHIFT) != 0;
    uint32_t c = 0;

    if ((code & ON_ANOTHER_PART) != 0) {
        const uint32_t key = code & ~(uint32_t)ON_ANOTHER_PART;

        if (key == KEY_ENTER) {
            return '\r';
        }
        return key == KEY_SLASH ? '/' : 0;
    }
    if (shift && code == KEY_3) {
        return POUND;
    }
    if (code == KEY_BESIDE_LEFT_SHIFT) {
        c = shift ? '|' : '\\';
    } else if (code < sizeof plain - 1) {
        c = (uint8_t)(shift ? shifted[code] : plain[code]);
    }
    if (capitals && is_letter(c)) {
        c ^= 'a' - 'A';
    }
    if ((modifiers & WINDOW_CONTROL) != 0 && c >= '@' && c < DELETE) {
        c &= 31;
    }
    return c;
}

void keys_complete(struct window_event *event)
{
    if (event->kind == WINDOW_CHOSEN) {
        modifiers = 0;
        return;
    }
    if (event->kind != WINDOW_KEY) {
        return;
    }
    const uint32_t code = event->is.key.code;
    const bool is_down = event->is.key.is_down != 0;
    if (code == KEY_LEFT_SHIFT || code == KEY_RIGHT_SHIFT) {
        set_modifier(WINDOW_SHIFT, is_down);
    } else if ((code & ~(uint32_t)ON_ANOTHER_PART) == KEY_CONTROL) {
        set_modifier(WINDOW_CONTROL, is_down);
    } else if (code == KEY_CAPS_LOCK && is_down) {
        capitals = !capitals;
    }
    event->is.key.character = character_of(code);
    event->is.key.modifiers = modifiers;
}
