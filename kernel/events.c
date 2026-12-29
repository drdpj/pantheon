/* What has happened to the windows of each box, until the box asks. */
#include "desktop.h"

enum {
    QUEUE_SIZE = 64,
};

struct queue {
    struct window_event events[QUEUE_SIZE];
    uint32_t first;
    uint32_t count;
};

static struct queue queues[MOST_BOXES];

static struct queue *queue_of(const struct box *box)
{
    return &queues[box - boxes];
}

/* If the last event says that the pointer moved, and this one says the same with no other
   difference, this can take its place. So a program that is busy doesn't get a long list. */
static bool replaces_last(const struct queue *queue, const struct window_event *event)
{
    const struct window_event *last =
        &queue->events[(queue->first + queue->count + QUEUE_SIZE - 1) % QUEUE_SIZE];

    return queue->count != 0 && last->kind == event->kind && last->window == event->window &&
           (event->kind == WINDOW_SIZED || (event->kind == WINDOW_POINTER &&
                                            last->is.pointer.buttons == event->is.pointer.buttons));
}

/* The pictures that the kernel looks after have no events. Their boxes don't know about windows. */
void events_add(const struct window *window, struct window_event event, bool matters)
{
    struct queue *queue = queue_of(window->box);

    if (window->is_whole) {
        return;
    }
    event.window = (window_t)window->number;
    event.ticks = interrupts_ticks;
    if (replaces_last(queue, &event)) {
        queue->count--;
    }
    if (queue->count >= (matters ? QUEUE_SIZE : QUEUE_SIZE / 2)) {
        return;
    }
    queue->events[(queue->first + queue->count) % QUEUE_SIZE] = event;
    queue->count++;
    window->box->is_woken = true;
}

bool events_take(const struct box *box, struct window_event *event)
{
    struct queue *queue = queue_of(box);

    if (queue->count == 0) {
        return false;
    }
    *event = queue->events[queue->first];
    queue->first = (queue->first + 1) % QUEUE_SIZE;
    queue->count--;
    return true;
}

/* The box may open another window with the same number, which these aren't for. */
void events_forget_window(const struct window *window)
{
    struct queue *queue = queue_of(window->box);
    const uint32_t count = queue->count;

    queue->count = 0;
    for (uint32_t i = 0; i < count; i++) {
        const struct window_event event = queue->events[(queue->first + i) % QUEUE_SIZE];

        if (window->is_whole || event.window != (window_t)window->number) {
            queue->events[(queue->first + queue->count) % QUEUE_SIZE] = event;
            queue->count++;
        }
    }
}

void events_forget(const struct box *box)
{
    queue_of(box)->count = 0;
}
