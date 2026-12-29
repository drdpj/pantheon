/* Blocks of the discs that are kept in memory, for Pantheon's own filing system. All the boxes
   share them. What a box writes here goes to the disc later, together with what else there is by
   then. So a file that is soon deleted never gets there, and a memory card lasts longer.

   The filing system may lose its last changes when the power goes, but must never be left with half
   of one. For that a summary, which makes a change the truth, is only written after everything else
   has been. And it is only written while no box has the lock, as such a box may be counting on what
   is on the disc. */
#include "kernel.h"

enum {
    MOST_KEPT = 1024,              /* pages, so 4 MB */
    PAGE_BLOCKS = PAGE_SIZE / 512, /* the disc's blocks in one */
    RUN = 16,                      /* pages that are written together */
    WAIT_AFTER_LAST = 200,         /* ticks with no more changes, before they are written */
    WAIT_AFTER_FIRST = 1000,       /* but no longer than this */
    WAIT_AFTER_FAILURE = 500,
};

enum kept_state {
    KEPT_NOTHING = 0,
    KEPT_WRITTEN, /* the disc has the same */
    KEPT_CHANGED,
    KEPT_SUMMARY, /* changed, and must be written last */
};

static struct kept {
    enum kept_state state;
    uint32_t disc;
    uint32_t block; /* the first of PAGE_BLOCKS */
    uint32_t used;  /* when it was last wanted */
    void *page;     /* it keeps this, even if there is nothing in it */
} kept[MOST_KEPT];

static uint32_t uses;
static uint32_t changed_count;
static uint32_t first_change; /* when */
static uint32_t last_change;
static uint32_t failed_at;
static bool has_failed;

static bool is_changed(const struct kept *is)
{
    return is->state == KEPT_CHANGED || is->state == KEPT_SUMMARY;
}

static struct kept *find(uint32_t disc, uint32_t block)
{
    for (uint32_t i = 0; i < MOST_KEPT; i++) {
        if (kept[i].state != KEPT_NOTHING && kept[i].block == block && kept[i].disc == disc) {
            uses++;
            kept[i].used = uses;
            return &kept[i];
        }
    }
    return 0;
}

/* ---- Writing to the disc ---- */

static void set_written(struct kept *is)
{
    is->state = KEPT_WRITTEN;
    changed_count--;
}

/* Finds the changed page with the smallest number from some block on. */
static struct kept *find_changed(uint32_t disc, uint32_t from, enum kept_state state)
{
    struct kept *found = 0;

    for (uint32_t i = 0; i < MOST_KEPT; i++) {
        if (kept[i].state == state && kept[i].disc == disc && kept[i].block >= from &&
            (!found || kept[i].block < found->block)) {
            found = &kept[i];
        }
    }
    return found;
}

/* Writes one page, and those that follow it on the disc, in one piece. A memory card likes a few
   large pieces much better than many small ones. */
static bool write_run(struct kept *first)
{
    static uint8_t bytes[RUN * PAGE_SIZE] __attribute__((aligned(8)));
    struct kept *run[RUN] = {first};
    uint32_t count = 0;

    for (struct kept *is = first; is; count++) {
        run[count] = is;
        copy_bytes(bytes + ((uintptr_t)count * PAGE_SIZE), is->page, PAGE_SIZE);
        const uint32_t next = is->block + PAGE_BLOCKS;
        is = count + 1 < RUN && first->state == KEPT_CHANGED
                 ? find_changed(first->disc, next, KEPT_CHANGED)
                 : 0;
        if (is && is->block != next) {
            is = 0;
        }
    }
    if (!disc_write(first->disc, first->block, count * PAGE_BLOCKS, bytes)) {
        has_failed = true;
        failed_at = kernel_ticks;
        log_text("kernel: a disc can't be written, block");
        log_number(first->block);
        return false;
    }
    for (uint32_t i = 0; i < count; i++) {
        set_written(run[i]);
    }
    return true;
}

/* Writes one run, if there is anything to write. A summary goes only when there is nothing else.
   Returns false if there is nothing more, or it fails. */
static bool write_next(uint32_t disc, bool with_summary)
{
    struct kept *is = find_changed(disc, 0, KEPT_CHANGED);

    if (!is && with_summary) {
        is = find_changed(disc, 0, KEPT_SUMMARY);
    }
    return is && write_run(is);
}

bool cache_sync(uint32_t disc)
{
    while (write_next(disc, true)) {
    }
    return !find_changed(disc, 0, KEPT_CHANGED) && !find_changed(disc, 0, KEPT_SUMMARY);
}

/* A little is written at each tick, so that nothing has to wait for long. */
void cache_tick(void)
{
    const bool is_quiet = kernel_ticks - last_change >= WAIT_AFTER_LAST;
    const bool is_late = kernel_ticks - first_change >= WAIT_AFTER_FIRST;

    if (changed_count == 0 || !(is_quiet || is_late) || !disc_is_locked_by(0) ||
        (has_failed && kernel_ticks - failed_at < WAIT_AFTER_FAILURE)) {
        return;
    }
    has_failed = false;
    for (uint32_t disc = 0; disc < MOST_DISCS_KEPT; disc++) {
        if (write_next(disc, true)) {
            return;
        }
    }
}

/* ---- Room ---- */

/* Finds the page that hasn't been wanted for the longest time, and that the disc has too. */
static struct kept *find_oldest(void)
{
    struct kept *oldest = 0;

    for (uint32_t i = 0; i < MOST_KEPT; i++) {
        if (kept[i].state == KEPT_WRITTEN && (!oldest || kept[i].used < oldest->used)) {
            oldest = &kept[i];
        }
    }
    return oldest;
}

/* Finds a place with nothing in it. Most have no page yet, and get one if there is enough
   memory. */
static struct kept *find_empty(void)
{
    enum {
        LEAVE = 1024, /* pages, for the boxes */
    };

    for (uint32_t i = 0; i < MOST_KEPT; i++) {
        if (kept[i].state != KEPT_NOTHING) {
            continue;
        }
        if (!kept[i].page && memory_free_count > LEAVE) {
            kept[i].page = memory_take();
        }
        if (kept[i].page) {
            return &kept[i];
        }
    }
    return 0;
}

/* Makes room for a page. If all of them have changes, some of those are written now. */
static struct kept *take(uint32_t disc, uint32_t block)
{
    struct kept *is = find_empty();

    if (!is) {
        is = find_oldest();
    }
    for (uint32_t other = 0; !is && other < MOST_DISCS_KEPT; other++) {
        (void)write_next(other, false);
        is = find_oldest();
    }
    if (is) {
        uses++;
        is->used = uses;
        is->disc = disc;
        is->block = block;
        is->state = KEPT_NOTHING;
    }
    return is;
}

/* ---- What boxes ask for ---- */

bool cache_read(uint32_t disc, uint32_t block, uint8_t *to)
{
    struct kept *is = find(disc, block);

    if (!is) {
        is = take(disc, block);
        if (!is) {
            return disc_read(disc, block, PAGE_BLOCKS, to);
        }
        if (!disc_read(disc, block, PAGE_BLOCKS, is->page)) {
            return false;
        }
        is->state = KEPT_WRITTEN;
    }
    copy_bytes(to, is->page, PAGE_SIZE);
    return true;
}

bool cache_write(uint32_t disc, uint32_t block, const uint8_t *from, bool is_summary)
{
    struct kept *is = find(disc, block);

    if (!is) {
        is = take(disc, block);
    }
    if (!is) { /* there is no memory at all, so nothing can wait */
        return cache_sync(disc) && disc_write(disc, block, PAGE_BLOCKS, from);
    }
    copy_bytes(is->page, from, PAGE_SIZE);
    last_change = kernel_ticks;
    if (!is_changed(is)) {
        first_change = changed_count == 0 ? kernel_ticks : first_change;
        changed_count++;
    }
    is->state = is_summary ? KEPT_SUMMARY : KEPT_CHANGED;
    return true;
}

bool cache_is_written(uint32_t disc, uint32_t block)
{
    const struct kept *is = find(disc, block);

    return !is || !is_changed(is);
}

void cache_forget(uint32_t disc, uint32_t block)
{
    struct kept *is = find(disc, block);

    if (is) {
        changed_count -= is_changed(is);
        is->state = KEPT_NOTHING;
    }
}

/* Something else has written to the disc itself. */
void cache_forget_all(uint32_t disc, uint32_t block, uint32_t count)
{
    for (uint32_t i = 0; i < MOST_KEPT; i++) {
        if (kept[i].state != KEPT_NOTHING && kept[i].disc == disc &&
            kept[i].block < block + count && kept[i].block + PAGE_BLOCKS > block) {
            changed_count -= is_changed(&kept[i]);
            kept[i].state = KEPT_NOTHING;
        }
    }
}
