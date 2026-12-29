/* The memory that a box has from when it starts until it is free again: what it shares with the
   kernel, its windows and its queue of events. All the rest is its space, which goes when it stops.
 */
#include "desktop.h"

/* Where the pages are that each box shares with the kernel, or 0. Only the tests read this: they
   look at the machine's memory from outside. */
static volatile uint32_t box_places[MOST_BOXES][SHARED_PAGES];

struct box *boxes_used[MOST_BOXES];
uint32_t boxes_used_count;

/* The others stay in the same order. */
static void take_from_used(const struct box *box)
{
    uint32_t to = 0;

    for (uint32_t i = 0; i < boxes_used_count; i++) {
        if (boxes_used[i] != box) {
            boxes_used[to] = boxes_used[i];
            to++;
        }
    }
    boxes_used_count = to;
}

void box_forget_pages(struct box *box)
{
    void *const others[] = {box->queue, box->sums};

    take_from_used(box);
    window_forget_box(box);
    for (uint32_t i = 0; i < SHARED_PAGES; i++) {
        if (box->pages[i]) {
            memory_give_back(box->pages[i]);
        }
        box->pages[i] = 0;
        box_places[box - boxes][i] = 0;
    }
    for (uint32_t i = 0; i < sizeof others / sizeof *others; i++) {
        if (others[i]) {
            memory_give_back(others[i]);
        }
    }
    box->queue = 0;
    box->sums = 0;
    box->shared = 0;
}

/* Those that are there already need some too, so the last pages aren't for a new box. */
bool box_take_pages(struct box *box)
{
    enum {
        KEPT_FOR_OTHERS = 512,
    };

    if (memory_free_count < KEPT_FOR_OTHERS) {
        return false;
    }
    for (uint32_t i = 0; i < SHARED_PAGES; i++) {
        box->pages[i] = memory_take();
        box_places[box - boxes][i] = memory_physical(box->pages[i]);
    }
    box->queue = memory_take();
    box->shared = box->pages[0];
    boxes_used[boxes_used_count] = box;
    boxes_used_count++;
    return true;
}
