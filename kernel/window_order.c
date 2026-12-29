/* Which windows are shown, and which is in front of which. Those that the user has made small are
   tiles: tile.c draws them. */
#include "desktop.h"

enum {
    MOST_WINDOWS = MOST_BOXES * (WINDOW_MOST + 1),
};

/* From the front to the back. */
static struct window *order[MOST_WINDOWS];
static uint32_t count;

static struct window *dock; /* or null */
/* Those that are only tiles, in the order in which they became that. */
static struct window *tiles[MOST_WINDOWS];
static uint32_t tile_count;

/* ---- Finding them ---- */

struct window *window_at_depth(uint32_t depth)
{
    return depth < count ? order[depth] : 0;
}

struct window *window_in_front(void)
{
    return window_at_depth(0);
}

struct window *window_dock(void)
{
    return dock;
}

struct window *window_tile(uint32_t number)
{
    return number < tile_count ? tiles[number] : 0;
}

static bool is_in(struct area area, int32_t x, int32_t y)
{
    return x >= area.left && x < area.right && y >= area.top && y < area.bottom;
}

struct window *window_covering(int32_t x, int32_t y)
{
    if (dock && is_in(window_outside(dock), x, y)) {
        return dock;
    }
    for (uint32_t i = 0; i < count; i++) {
        if (is_in(window_outside(order[i]), x, y)) {
            return order[i];
        }
    }
    return 0;
}

/* ---- The order ---- */

/* The keyboard goes from one window to another. Either can be null. */
static void move_keyboard(const struct window *from, const struct window *to)
{
    struct window_event event = {.kind = WINDOW_CHOSEN};

    if (from == to) {
        return;
    }
    if (from) {
        from->box->shared->has_keyboard = 0;
        front_release_keys(from->box);
        events_add(from, event, true);
        window_redraw(from);
    }
    if (to) {
        to->box->shared->has_keyboard = 1;
        event.is.chosen.has_keyboard = 1;
        events_add(to, event, true);
        window_redraw(to);
    }
    sound_play_for(to ? to->box : 0);
}

/* Takes a window out of the order. */
static void take_out(const struct window *window)
{
    uint32_t to = 0;

    for (uint32_t i = 0; i < count; i++) {
        if (order[i] != window) {
            order[to] = order[i];
            to++;
        }
    }
    count = to;
}

static void put_in(struct window *window, uint32_t depth)
{
    for (uint32_t i = count; i > depth; i--) {
        order[i] = order[i - 1];
    }
    order[depth] = window;
    count++;
}

void window_bring_to_front(struct window *window)
{
    const struct window *old = window_in_front();

    take_out(window);
    put_in(window, 0);
    move_keyboard(old, window);
}

void window_choose_this(struct window *window)
{
    for (uint32_t i = 0; i < MOST_BOXES; i++) {
        boxes[i].is_wanted = false;
    }
    window_bring_to_front(window);
}

void window_choose_box(const struct box *box)
{
    for (uint32_t i = 0; i < count; i++) {
        if (order[i]->box == box) {
            window_choose_this(order[i]);
            return;
        }
    }
    for (uint32_t i = 0; i < tile_count; i++) {
        if (tiles[i]->box == box) {
            window_bring_back(tiles[i]);
            return;
        }
    }
}

/* One that has stopped isn't running it any more. */
static bool has_program(const struct window *window, uint32_t program, const char *name)
{
    return window->box->state != BOX_STOPPED && window->box->program == program &&
           (program != PROGRAM_RUN || is_same_text(window->box->name, name));
}

bool window_choose_program(uint32_t program, const char *name)
{
    struct window *found = 0;

    for (uint32_t i = count; i > 0; i--) {
        struct window *window = order[i - 1];

        /* From the back. If one is in front, the first that is found is another, so clicking again
           and again shows each in turn. */
        if (has_program(window, program, name) &&
            (!found || !has_program(window_in_front(), program, name))) {
            found = window;
        }
    }
    for (uint32_t i = 0; i < tile_count && !found; i++) {
        if (has_program(tiles[i], program, name)) {
            window_bring_back(tiles[i]);
            return true;
        }
    }
    if (found) {
        window_bring_to_front(found);
    }
    return found != 0;
}

void window_choose_next(void)
{
    if (count != 0) {
        window_choose_this(order[count - 1]);
    }
}

/* ---- Showing and hiding ---- */

/* A new window only goes to the front if its box is there already, or nothing is, or the user has
   just started it. Otherwise it would take what is being typed to another. */
void window_show(struct window *window)
{
    const struct window *front = window_in_front();

    if (window->is_shown || window->is_small) {
        return;
    }
    window->is_shown = true;
    if ((window->flags & WINDOW_IS_DOCK) != 0) {
        dock = window;
        window_redraw(window);
        return;
    }
    if (!front || front->box == window->box || window->box->is_wanted) {
        window->box->is_wanted = false;
        put_in(window, 0);
        move_keyboard(front, window);
    } else {
        put_in(window, 1);
    }
    window_redraw(window);
}

/* Takes a window out of the tiles, if it is there. */
static void take_from_tiles(struct window *window)
{
    uint32_t to = 0;

    tile_all_changed();
    for (uint32_t i = 0; i < tile_count; i++) {
        if (tiles[i] != window) {
            tiles[to] = tiles[i];
            to++;
        }
    }
    tile_count = to;
    window->is_small = false;
}

void window_make_small(struct window *window)
{
    const struct window *front = window_in_front();

    if (window->is_small || !window->is_shown || window == dock) {
        return;
    }
    window_redraw(window);
    window->is_shown = false;
    window->is_small = true;
    pointer_forget(window);
    take_out(window);
    tiles[tile_count] = window;
    tile_count++;
    tile_all_changed();
    if (window == front) {
        move_keyboard(window, window_in_front());
    }
}

void window_bring_back(struct window *window)
{
    const struct window *old = window_in_front();

    take_from_tiles(window);
    window->is_shown = true;
    put_in(window, 0);
    move_keyboard(old, window);
    window_redraw(window);
}

/* The program is told of the new size, as when the corner is pulled. */
void window_make_full(struct window *window)
{
    const struct area now = {
        window->left,
        window->top,
        (int32_t)window->width,
        (int32_t)window->height,
    };
    struct area new = {
        FRAME_EDGE,
        FRAME_TITLE + FRAME_EDGE,
        SCREEN_WIDTH - DOCK_WIDTH - (2 * FRAME_EDGE),
        SCREEN_HEIGHT - TILES_HEIGHT - FRAME_TITLE - (2 * FRAME_EDGE),
    };

    if (window->is_full) {
        new = window->normal;
    } else {
        window->normal = now;
    }
    window->is_full = !window->is_full;
    window_move(window, new.left, new.top);
    window_stretch(window, (uint32_t)new.right, (uint32_t)new.bottom);
    const struct window_event sized = {
        .kind = WINDOW_SIZED,
        .is.size = {window->width, window->height},
    };
    events_add(window, sized, true);
}

void window_hide(struct window *window)
{
    window_redraw(window);
    if (window->is_small) {
        take_from_tiles(window);
    }
    if (window == dock) {
        dock = 0;
    }
    window->is_shown = false;
    window->is_open = false;
    pointer_forget(window);
    events_forget_window(window);
    const bool was_in_front = window == window_in_front();
    take_out(window);
    if (was_in_front) {
        move_keyboard(0, window_in_front());
    }
}
