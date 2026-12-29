/* Reads a USB device's description of its reports, as far as a pointer needs that. The description
   is a list of items: some give the size and range of what comes next, and others say what it is
   and that it is there. */
#include "../kernel.h"

/* The first byte of an item, without how long the item is. */
enum {
    ITEM_INPUT = 0x80,
    ITEM_USE_PAGE = 0x04,
    ITEM_LEAST = 0x14,
    ITEM_MOST = 0x24,
    ITEM_SIZE = 0x74, /* bits in each number */
    ITEM_REPORT = 0x84,
    ITEM_COUNT = 0x94, /* how many numbers */
    ITEM_USE = 0x08,
    ITEM_FIRST_USE = 0x18,
    ITEM_KIND_MASK = 0x0C, /* 0 for those that put something in a report */
    ITEM_LONG = 0xFE,
};

/* What a number is for: a page, and what is on it. */
enum {
    PAGE_DESK = 0x01,
    PAGE_BUTTONS = 0x09,
    USE_X = 0x30,
    USE_Y = 0x31,
};

enum {
    IS_CONSTANT = 1 << 0, /* it only fills the space */
    IS_RELATIVE = 1 << 2,
    MOST_USES = 8,
};

struct reader {
    struct layout *layout;
    uint32_t page;
    int32_t least;
    int32_t most;
    uint32_t size;
    uint32_t count;
    uint32_t report;
    uint32_t next_bit;
    uint32_t uses[MOST_USES];
    uint32_t use_count;
};

/* Makes a number of 1 to 32 bits as negative as it was. */
static int32_t extend(uint32_t number, uint32_t bits)
{
    const uint32_t top = 1u << (bits - 1);

    return (int32_t)((number ^ top) - top);
}

/* Notes where the numbers are that an input item is about. */
static void add_input(struct reader *reader, uint32_t flags)
{
    struct layout *layout = reader->layout;
    struct layout_field field = {
        .first_bit = reader->next_bit,
        .bits = reader->size,
        .least = reader->least,
        .most = reader->most,
        .is_place = (flags & IS_RELATIVE) == 0,
    };

    if ((flags & IS_CONSTANT) != 0 || (layout->x.bits != 0 && reader->report != layout->report)) {
        return;
    }
    if (reader->page == PAGE_BUTTONS && layout->buttons.bits == 0) {
        field.bits = reader->size * reader->count;
        layout->buttons = field;
        layout->report = reader->report;
        return;
    }
    for (uint32_t i = 0; i < reader->count && i < reader->use_count; i++) {
        if (reader->page == PAGE_DESK && reader->uses[i] == USE_X) {
            layout->x = field;
            layout->report = reader->report;
        } else if (reader->page == PAGE_DESK && reader->uses[i] == USE_Y) {
            layout->y = field;
        }
        field.first_bit += reader->size;
    }
}

static void read_item(struct reader *reader, uint32_t kind, uint32_t value, uint32_t bits)
{
    const int32_t number = bits != 0 ? extend(value, bits) : 0;

    switch (kind) {
    case ITEM_USE_PAGE:
        reader->page = value;
        break;
    case ITEM_LEAST:
        reader->least = number;
        break;
    case ITEM_MOST:
        reader->most = number;
        break;
    case ITEM_SIZE:
        reader->size = value;
        break;
    case ITEM_COUNT:
        reader->count = value;
        break;
    case ITEM_REPORT:
        reader->report = value;
        reader->next_bit = 0;
        break;
    case ITEM_USE:
    case ITEM_FIRST_USE:
        if (reader->use_count < MOST_USES) {
            reader->uses[reader->use_count] = value;
            reader->use_count++;
        }
        break;
    case ITEM_INPUT:
        add_input(reader, value);
        reader->next_bit += reader->size * reader->count;
        break;
    default:
        break;
    }
    if ((kind & ITEM_KIND_MASK) == 0) {
        reader->use_count = 0;
    }
}

bool layout_read(struct layout *layout, const uint8_t *description, uint32_t length)
{
    const struct layout empty = {0};
    struct reader reader = {.layout = layout};
    uint32_t place = 0;

    *layout = empty;
    while (place < length && description[place] != ITEM_LONG) {
        const uint32_t first = description[place];
        const uint32_t size = (first & 3) == 3 ? 4 : first & 3;
        uint32_t value = 0;

        if (size > length - place - 1) {
            break;
        }
        for (uint32_t i = 0; i < size; i++) {
            value |= (uint32_t)description[place + 1 + i] << (8 * i);
        }
        read_item(&reader, first & ~3u, value, 8 * size);
        place += 1 + size;
    }
    return layout->x.bits != 0 && layout->x.bits <= 32 && layout->y.bits != 0 &&
           layout->y.bits <= 32;
}

int32_t layout_number(const struct layout_field *field, const uint8_t *report, uint32_t length)
{
    uint32_t number = 0;

    for (uint32_t i = 0; i < field->bits && i < 32; i++) {
        const uint32_t bit = field->first_bit + i;

        if (bit / 8 < length) {
            number |= (uint32_t)(report[bit / 8] >> (bit % 8) & 1) << i;
        }
    }
    return field->least < 0 && field->bits - 1 < 32 ? extend(number, field->bits) : (int32_t)number;
}
