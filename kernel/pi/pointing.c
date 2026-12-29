/* A USB mouse, or anything else that has a pointer: QEMU's tablet says where it is, and not how far
   it has moved. It must be plugged in when the Pi starts. */
#include "../desktop.h"
#include "../../../decompile/pi/pi.h"
#include "../../../decompile/pi/usb.h"

enum {
    MOST_MICE = 4,
};

static struct mouse {
    struct usb_input *input;
    struct layout layout;
} mice[MOST_MICE];

static uint32_t count;

/* Gets the description of what its reports have in them. */
static bool get_layout(struct mouse *mouse)
{
    enum {
        DESCRIBE_REPORT = 0x22,
        LONGEST = 512,
    };

    static uint8_t description[LONGEST];
    const uint32_t length = mouse->input->description_size < LONGEST
                                ? mouse->input->description_size
                                : (uint32_t)LONGEST;
    const struct usb_request request = {
        .type = USB_TO_US | USB_ABOUT_INTERFACE,
        .request = USB_GET_DESCRIPTOR,
        .value = DESCRIBE_REPORT << 8,
        .index = (uint16_t)mouse->input->interface,
        .length = (uint16_t)length,
    };

    return usb_control(mouse->input->device, &request, description) &&
           layout_read(&mouse->layout, description, length);
}

void pointing_begin(struct usb_input *input)
{
    enum {
        SET_IDLE = 0x0A,
    };
    const struct usb_request request = {
        .type = USB_OF_CLASS | USB_ABOUT_INTERFACE,
        .request = SET_IDLE, /* only send a report when something has changed */
        .index = (uint16_t)input->interface,
    };

    if (count == MOST_MICE) {
        return;
    }
    mice[count].input = input;
    if (get_layout(&mice[count])) {
        (void)usb_control(input->device, &request, 0);
        count++;
    }
}

/* A place on the screen. The device has numbers of its own from one edge to the other. */
static int32_t place_of(const struct layout_field *field, int32_t number, int32_t size)
{
    enum {
        LARGEST = 1 << 20, /* so that nothing below is too large for 32 bits */
    };

    uint32_t range = (uint32_t)field->most - (uint32_t)field->least;
    uint32_t from_edge = (uint32_t)number - (uint32_t)field->least;

    while (range >= LARGEST) {
        range /= 2;
        from_edge /= 2;
    }
    from_edge = from_edge < range ? from_edge : range;
    return (int32_t)(from_edge * (uint32_t)size / (range + 1));
}

static void use_report(const struct layout *layout, const uint8_t *report, uint32_t length)
{
    if (layout->report != 0) {
        if (report[0] != layout->report) {
            return;
        }
        report++;
        length--;
    }
    const int32_t x = layout_number(&layout->x, report, length);
    const int32_t y = layout_number(&layout->y, report, length);
    /* The first three are the same, in the same order, as enum window_buttons. */
    const uint32_t buttons = (uint32_t)layout_number(&layout->buttons, report, length) & 7;

    if (layout->x.is_place) {
        pointer_set(place_of(&layout->x, x, SCREEN_WIDTH), place_of(&layout->y, y, SCREEN_HEIGHT),
                    buttons);
    } else {
        pointer_move(x, y, buttons);
    }
}

void pointing_tick(void)
{
    for (uint32_t i = 0; i < count; i++) {
        uint8_t report[USB_LONGEST_REPORT];
        const uint32_t length = usb_poll(mice[i].input, report);

        if (length != 0) {
            use_report(&mice[i].layout, report, length);
        }
    }
}
