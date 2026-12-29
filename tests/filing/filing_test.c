/* Tests the filing system on a disc in memory. It is an ordinary program.
   usage: filing_test SEED COUNT

   Each of COUNT sessions makes random changes, and compares the disc with what should be on it. At
   random moments the power goes, and then the disc must be whole, and have what it had at one of
   the last changes. After that, blocks are spoilt, and the repair must save the rest. */
#include "../../filing/pfs.h"
#include "model.h"
#include "ram_disc.h"
#include <stdio.h>
#include <stdlib.h>
#include <string.h>

enum {
    MARKS = 4 * PFS_MAP_WORDS,
    STEPS = 150,
    SMALL = 100, /* blocks */
};

static uint32_t marks[MARKS];
static uint32_t marks_words =
    MARKS; /* with fewer, the check goes through the disc again and again */
static uint32_t cuts;
static uint32_t spoilt;
static uint32_t lost;
static uint32_t full;
static bool is_loud;
static bool is_always_loud;

static void say(const struct pfs_check *check, const char *path, const char *what)
{
    (void)check;
    if (is_loud || is_always_loud) {
        printf("    %s %s\n", path, what);
    }
}

/* Checks a disc. Returns how many problems there are. */
static uint32_t check_disc(struct pfs *fs)
{
    struct pfs_check check = {.say = say, .marks = marks, .marks_words = marks_words};

    return pfs_check(fs, &check) < 0 ? 1 : check.problems;
}

static void must_be_whole(struct pfs *fs, const char *when)
{
    is_loud = true;
    if (check_disc(fs) != 0) {
        give_up("the check found something", when);
    }
    is_loud = false;
}

/* ---- The power ---- */

/* The disc must have what one of the last changes left: any since the one that is surely there. */
static void check_cut(struct ram_disc *disc, const uint64_t *sums, uint32_t count)
{
    static struct pfs fs;

    cuts++;
    if (pfs_open(&fs, &disc->device) < 0) {
        give_up("it doesn't open", "after the power went");
    }
    must_be_whole(&fs, "after the power went");
    const uint64_t sum = disc_sum(&fs);
    for (uint32_t i = 0; i < count; i++) {
        if (sums[i] == sum) {
            return;
        }
    }
    give_up("it has something else", "after the power went");
}

/* ---- Spoiling ---- */

/* Changes a byte of a block, or gives the block what it had some time ago, as if the disc had lost
   what was written to it since. */
static void spoil_block(uint8_t *block, const uint8_t *before)
{
    if (before && random_below(2) == 0) {
        (void)memcpy(block, before, PFS_BLOCK_SIZE);
    } else {
        block[random_below(PFS_BLOCK_SIZE)] ^= (uint8_t)(1 + random_below(255));
    }
}

/* Spoils some blocks of a disc that is whole, and repairs it. "before" is the same disc some time
   ago. */
static void spoil(const struct ram_disc *from, const struct ram_disc *before,
                  const struct model *model, uint32_t count)
{
    static struct pfs fs;
    struct ram_disc disc;
    struct pfs_check check = {.say = say, .marks = marks, .marks_words = marks_words};
    uint32_t in_use = 0;
    bool is_summary_lost = false;

    ram_disc_copy(from, &disc);
    for (uint32_t i = 0; i < count; i++) {
        uint32_t block = random_below(disc.device.block_count);

        for (uint32_t tries = 0; tries < 200000 && !disc.on_disc[block]; tries++) {
            block = random_below(disc.device.block_count);
        }
        if (disc.on_disc[block]) {
            spoil_block(disc.on_disc[block], before->on_disc[block]);
            in_use++;
            is_summary_lost |= block < 3;
        }
    }
    /* If the check finds nothing, everything must be there. But if the newest summary was lost, the
       disc is just as it was before the last change, and nothing can tell. */
    if (!is_summary_lost && pfs_open(&fs, &disc.device) >= 0 && check_disc(&fs) == 0 &&
        model_differences(model, &fs) != 0) {
        give_up("the check missed something", "");
    }
    const result_t result = pfs_repair(&fs, &disc.device, &check);
    if (result == -FILING_DISC_FULL && from->device.block_count < SMALL) {
        full++; /* old copies of files have come back, and there is no room to put things right */
        ram_disc_end(&disc);
        return;
    }
    if (result < 0) {
        printf("%d, on a disc of %u blocks\n", result, from->device.block_count);
        give_up("the repair failed", "");
    }
    must_be_whole(&fs, "after the repair");
    spoilt += in_use;
    lost += model_differences(model, &fs);
    ram_disc_end(&disc);
}

/* ---- Sessions ---- */

/* Makes a change, with the power perhaps going in the middle of it. */
static void change(struct ram_disc *disc, struct pfs *fs, struct model *model, uint32_t largest,
                   uint64_t *sums, uint32_t *count)
{
    struct ram_disc cut = {.steps = 0};

    disc->cut = &cut;
    disc->cut_at = random_below(3) == 0 ? disc->steps + 1 + random_below(30) : 0;
    model_step(model, fs, largest);
    if (random_below(8) == 0 && disc->device.sync(&disc->device)) {
        sums[0] = model_sum(model); /* the disc can't have less than this now */
        *count = 1;
        if (cut.on_disc) {
            /* It may have been cut before that, and the older sums have gone. */
            ram_disc_end(&cut);
            cut.on_disc = 0;
        }
    } else {
        sums[*count] = model_sum(model);
        (*count)++;
    }
    disc->cut_at = 0;
    if (cut.on_disc) {
        check_cut(&cut, sums, *count);
        ram_disc_end(&cut);
    }
}

static void session(uint32_t seed)
{
    static const uint32_t sizes[] = {16, 40, 300, 4000, 4000, 70000};
    static struct pfs fs;
    static struct model model;
    static uint64_t sums[STEPS + 2];
    struct ram_disc disc;
    struct ram_disc before;
    uint32_t count = 1;

    random_start(seed);
    marks_words = random_below(2) == 0 ? (uint32_t)MARKS : (uint32_t)PFS_MAP_WORDS;
    const uint32_t size = sizes[random_below(sizeof sizes / sizeof *sizes)];
    const uint32_t largest = size < 1000 ? 30000 : 3000000;
    ram_disc_start(&disc, size);
    if (pfs_format(&fs, &disc.device) < 0) {
        give_up("it can't be formatted", "");
    }
    sums[0] = 0;
    for (uint32_t i = 0; i < STEPS; i++) {
        change(&disc, &fs, &model, largest, sums, &count);
        if (random_below(10) == 0 && pfs_open(&fs, &disc.device) < 0) {
            give_up("it doesn't open again", ""); /* as another box would */
        }
        if (i == STEPS - 12) {
            ram_disc_copy(&disc, &before);
        }
        if (i % 50 == 49 && disc_sum(&fs) != model_sum(&model)) {
            give_up("the disc isn't right", "");
        }
    }
    must_be_whole(&fs, "at the end");
    (void)disc.device.sync(&disc.device);
    for (uint32_t i = 0; i < 6 && size < 70000; i++) {
        spoil(&disc, &before, &model, 1 + (i / 4 * 5));
    }
    model_end(&model);
    ram_disc_end(&before);
    ram_disc_end(&disc);
}

/* A directory with thousands of files. They must come in order, and all go again. */
static void large_directory(void)
{
    enum {
        FILES = 4001,
        STEP = 1777, /* so that they come in another order */
    };

    static struct pfs fs;
    struct ram_disc disc;
    const struct file file = {.length = 10};
    char path[MODEL_PATH];

    ram_disc_start(&disc, 8000);
    disc.is_calm = true;
    bool is_good = pfs_format(&fs, &disc.device) >= 0;
    const struct filing_system *system = fs.volume.system;
    for (uint32_t i = 0; i < FILES && is_good; i++) {
        (void)snprintf(path, sizeof path, "$.n%05u", i * STEP % FILES);
        is_good = system->save(&fs.volume, path, &file, "0123456789") >= 0;
        is_good &= i % 100 != 0 || disc.device.sync(&disc.device);
    }
    must_be_whole(&fs, "with many files");
    for (uint32_t i = 0; i < FILES && is_good; i++) {
        struct file found;

        (void)snprintf(path, sizeof path, "n%05u", i);
        is_good = system->list(&fs.volume, "$", i, &found) == 1 && strcmp(found.name, path) == 0;
    }
    for (uint32_t i = 0; i < FILES && is_good; i++) {
        (void)snprintf(path, sizeof path, "$.n%05u", i * STEP % FILES);
        is_good = system->remove(&fs.volume, path) >= 0;
    }
    must_be_whole(&fs, "when they have gone");
    if (!is_good || fs.work.root.length != 0 || fs.work.root.root.block != 0) {
        give_up("a large directory", path);
    }
    ram_disc_end(&disc);
}

int main(int count, char **arguments)
{
    if (count != 3) {
        (void)fprintf(stderr, "usage: filing_test SEED COUNT\n");
        return EXIT_FAILURE;
    }
    is_always_loud = getenv("LOUD") != 0;
    const uint32_t first = (uint32_t)strtoul(arguments[1], 0, 10);
    const uint32_t sessions = (uint32_t)strtoul(arguments[2], 0, 10);
    large_directory();
    for (uint32_t i = 0; i < sessions; i++) {
        printf("session %u\r", first + i);
        (void)fflush(stdout);
        session(first + i);
    }
    printf("%u sessions, %u power cuts, %u blocks spoilt: %u files changed, %u discs too full\n",
           sessions, cuts, spoilt, lost, full);
    return EXIT_SUCCESS;
}
