/* The calls that windows/window.h makes. A box can give any arguments, so everything is checked. */
#include "desktop.h"

static void *pointer(uint32_t address)
{
    return (void *)(uintptr_t)address;
}

static uint32_t picture_size(uint32_t width, uint32_t height, uint32_t dot_bytes)
{
    const uint32_t bytes = window_row_bytes(width, dot_bytes) * height;

    return (bytes + PAGE_SIZE - 1) & ~(uint32_t)(PAGE_SIZE - 1);
}

static bool is_good_size(uint32_t width, uint32_t height)
{
    return width >= WINDOW_SMALLEST && width <= WINDOW_WIDEST && height >= WINDOW_SMALLEST &&
           height <= WINDOW_HIGHEST;
}

/* ---- Opening and closing ---- */

/* The number of a place for a new window, or WINDOW_MOST if there is none. */
static uint32_t find_place(struct box *box)
{
    uint32_t number = 0;

    while (number < WINDOW_MOST && window_find(box, number)) {
        number++;
    }
    return number;
}

static int32_t open_window(struct box *box, uint32_t address)
{
    struct window_description is;
    const uint32_t number = find_place(box);

    if (!space_prepare(&box->space, address, sizeof is, false)) {
        return CALL_REFUSED;
    }
    copy_bytes(&is, pointer(address), sizeof is);
    if (box->program != PROGRAM_DESK) {
        is.flags &= ~(uint32_t)WINDOW_IS_DOCK;
    }
    if (!is_good_size(is.width, is.height)) {
        return WINDOW_BAD_SIZE;
    }
    const uint32_t dot_bytes = is.format == WINDOW_COLOURED ? 4 : 1;
    if (number == WINDOW_MOST || !space_add(&box->space, BOX_WINDOWS + (number * WINDOW_ROOM),
                                            picture_size(is.width, is.height, dot_bytes))) {
        return WINDOW_NO_ROOM;
    }
    struct window *window = window_make(box, number);
    if (!window) {
        space_remove(&box->space, BOX_WINDOWS + (number * WINDOW_ROOM),
                     picture_size(is.width, is.height, dot_bytes));
        return WINDOW_NO_ROOM;
    }
    window->flags = is.flags;
    window->width = is.width;
    window->height = is.height;
    window->picture_width = is.width;
    window->picture_height = is.height;
    window->dot_bytes = dot_bytes;
    copy_text(window->title, is.title, sizeof window->title);
    window_place(window);
    return (int32_t)number;
}

static void remove_picture(const struct window *window)
{
    space_remove(&window->box->space, window_picture_address(window),
                 picture_size(window->picture_width, window->picture_height, window->dot_bytes));
}

static int32_t close_window(struct window *window)
{
    remove_picture(window);
    window_hide(window);
    return 0;
}

/* ---- Changing one ---- */

static int32_t set_title(struct window *window, uint32_t address)
{
    if (!space_prepare(&window->box->space, address, WINDOW_TITLE_SIZE, false)) {
        return CALL_REFUSED;
    }
    copy_text(window->title, pointer(address), sizeof window->title);
    window_redraw(window);
    return 0;
}

static int32_t choose(struct window *window)
{
    const struct window *front = window_in_front();

    if (!window->is_shown || !front || front->box != window->box) {
        return WINDOW_NOT_IN_FRONT;
    }
    window_bring_to_front(window);
    return 0;
}

static int32_t describe_picture(const struct window *window, uint32_t address)
{
    const struct window_picture picture = {
        .dots = pointer(window_picture_address(window)),
        .width = window->picture_width,
        .height = window->picture_height,
        .row_bytes = window_row_bytes(window->picture_width, window->dot_bytes),
    };

    if (!space_prepare(&window->box->space, address, sizeof picture, true)) {
        return CALL_REFUSED;
    }
    copy_bytes(pointer(address), &picture, sizeof picture);
    return 0;
}

/* The first of these shows the window. */
static int32_t show_change(struct window *window, uint32_t address)
{
    struct window_area is;

    if (!space_prepare(&window->box->space, address, sizeof is, false)) {
        return CALL_REFUSED;
    }
    copy_bytes(&is, pointer(address), sizeof is);
    if (is.left < 0 || is.top < 0 || is.left > WINDOW_WIDEST || is.top > WINDOW_HIGHEST ||
        is.width > WINDOW_WIDEST || is.height > WINDOW_HIGHEST) {
        return WINDOW_BAD_SIZE;
    }
    if (window->is_small) {
        tile_changed(window);
        return 0;
    }
    if (!window->is_shown) {
        window_show(window);
        return 0;
    }
    const struct area area = {
        .left = window->left + is.left,
        .top = window->top + is.top,
        .right = window->left + is.left + (int32_t)is.width,
        .bottom = window->top + is.top + (int32_t)is.height,
    };
    screen_changed(area);
    return 0;
}

static int32_t set_colour(struct window *window, uint32_t number, uint32_t colour)
{
    if (number >= COLOUR_COUNT) {
        return CALL_REFUSED;
    }
    window->colours[number] = colour;
    window_redraw(window);
    return 0;
}

/* The new picture has the address of the old, so that goes first. If there is no memory for the
   new one, there will be for the old size again, as nothing else can have taken it. */
static int32_t change_size(struct window *window, uint32_t width, uint32_t height)
{
    struct space *space = &window->box->space;
    const uint32_t address = window_picture_address(window);
    int32_t result = 0;

    if (!is_good_size(width, height)) {
        return WINDOW_BAD_SIZE;
    }
    remove_picture(window);
    if (space_add(space, address, picture_size(width, height, window->dot_bytes))) {
        window->picture_width = width;
        window->picture_height = height;
    } else {
        (void)space_add(
            space, address,
            picture_size(window->picture_width, window->picture_height, window->dot_bytes));
        result = WINDOW_NO_ROOM;
    }
    window_stretch(window, window->picture_width, window->picture_height);
    return result;
}

/* ---- Choosing one ---- */

static int32_t take_event(struct box *box, uint32_t address)
{
    struct window_event event;

    if (!space_prepare(&box->space, address, sizeof event, true)) {
        return CALL_REFUSED;
    }
    if (!events_take(box, &event)) {
        return 0;
    }
    copy_bytes(pointer(address), &event, sizeof event);
    return 1;
}

int32_t window_call(struct box *box, uint32_t call, uint32_t a, uint32_t b, uint32_t c)
{
    struct window *window = window_find(box, a);

    if (call == CALL_WINDOW_OPEN) {
        return open_window(box, a);
    }
    if (call == CALL_WINDOW_EVENT) {
        return take_event(box, a);
    }
    if (!window) {
        return WINDOW_NOT_YOURS;
    }
    switch (call) {
    case CALL_WINDOW_CLOSE:
        return close_window(window);
    case CALL_WINDOW_TITLE:
        return set_title(window, b);
    case CALL_WINDOW_CHOOSE:
        return choose(window);
    case CALL_WINDOW_PICTURE:
        return describe_picture(window, b);
    case CALL_WINDOW_CHANGED:
        return show_change(window, b);
    case CALL_WINDOW_COLOUR:
        return set_colour(window, b, c);
    case CALL_WINDOW_SIZE:
        return change_size(window, b, c);
    default:
        return CALL_REFUSED;
    }
}
