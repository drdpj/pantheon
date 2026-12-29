/* The commands for discs of Pantheon's own kind:

     discs             what there is, with a number for each
     format N yes      makes an empty disc. Without the "yes" it only says what would be lost
     check N           reads everything, and changes nothing
     repair N          puts right what can be
     sync              writes everything that the kernel still has in memory

   The first takes the place of the port's own. */
#include "../../decompile/panos/machine.h"
#include "../../decompile/system/prompt.h"
#include "../../decompile/system/system.h"
#include "discs.h"

enum {
    BLOCKS_IN_KILOBYTE = 2,
    /* Panos has 16 MB, so it can lend this for a while. It is enough for 4 GB at a time. */
    MARKS_WORDS = 32 * 1016,
};

static void put_line(const char *text)
{
    prompt_put(text);
    prompt_put("\n");
}

/* Writes one thing that is known about a disc. */
static void put_count(uint32_t number, const char *what)
{
    prompt_put_number(number, 10);
    put_line(what);
}

static void show_disc(uint32_t number)
{
    const char *kind = discs_kind((int)number);

    prompt_put_number(number, 10);
    prompt_put(kind ? kind : "of no known kind");
    prompt_put("  ");
    put_count(discs_size(number) / BLOCKS_IN_KILOBYTE, "KB");
}

void command_show_discs(const char *argument)
{
    (void)argument;
    for (uint32_t i = 0; i < MOST_DISCS; i++) {
        if (discs_size(i) != 0) {
            show_disc(i);
        }
    }
}

/* ---- Work ---- */

/* Reads a disc's number, and finds what follows it. Returns false, and says why, if there is no
   such disc or it has something else on it. */
static bool choose(const char *argument, uint32_t *number, const char **rest)
{
    while (*argument == ' ') {
        argument++;
    }
    *number = (uint32_t)(argument[0] - '0');
    *rest = argument + 1;
    if (argument[0] == 0 || *number >= MOST_DISCS || discs_size(*number) == 0) {
        put_line("Which disc? \"pc:discs\" shows their numbers");
        return false;
    }
    if (!discs_pfs_device(*number)) {
        prompt_put("Not that one: ");
        show_disc(*number);
        return false;
    }
    return true;
}

static void put_result(result_t result)
{
    if (result >= 0) {
        return;
    }
    if (((uint32_t)result & 0x70000000) != 0x70000000) {
        prompt_put_error(result);
    } else {
        put_line(filing_error_text((uint32_t)-result));
    }
}

static void say(const struct pfs_check *check, const char *path, const char *what)
{
    (void)check;
    prompt_put(path);
    prompt_put(" ");
    put_line(what);
}

/* Says so, if it is. */
static bool is_in_use(uint32_t number)
{
    if (!discs_is_in_use(number)) {
        return false;
    }
    put_line("Another box has a file open there. Close it first");
    return true;
}

/* ---- Format ---- */

static result_t do_format(struct pfs *fs, struct pfs_device *device, void *argument)
{
    (void)argument;
    return pfs_format(fs, device);
}

void command_format(const char *argument)
{
    const char *rest;
    uint32_t number;

    if (!choose(argument, &number, &rest)) {
        return;
    }
    if (!String_EqualNoCaseCC(rest, String_LengthS(rest), " yes", 4)) {
        prompt_put("Everything on this disc would be lost: ");
        show_disc(number);
        put_line("If that is right, type it again with \"yes\" after the number");
        return;
    }
    if (is_in_use(number)) {
        return;
    }
    const result_t result = discs_work(number, do_format, 0);
    put_result(result);
    if (result >= 0) {
        show_disc(number);
    }
}

/* ---- Check and repair ---- */

static result_t do_check(struct pfs *fs, struct pfs_device *device, void *argument)
{
    const result_t result = pfs_open(fs, device);

    return result < 0 ? result : pfs_check(fs, argument);
}

static result_t do_repair(struct pfs *fs, struct pfs_device *device, void *argument)
{
    return pfs_repair(fs, device, argument);
}

/* Does one of these with some of Panos's memory. */
static result_t work(uint32_t number, discs_work_t what, struct pfs_check *check)
{
    const struct pfs_check empty = {.say = say, .marks_words = MARKS_WORDS};
    address_t memory;
    result_t result = Store_SystemAllocate(&memory, MARKS_WORDS * 4);

    if (result < 0) {
        return result;
    }
    *check = empty;
    check->marks = AT(memory);
    result = discs_work(number, what, check);
    Store_SystemDeallocate(memory);
    return result;
}

static void show_check(uint32_t number)
{
    struct pfs_check check;
    const result_t result = work(number, do_check, &check);

    put_result(result);
    if (result < 0) {
        return;
    }
    put_count(check.files, "files");
    put_count(check.directories, "directories");
    put_count(check.blocks * (PFS_BLOCK_SIZE / 1024), "KB in use");
    if (check.problems == 0) {
        put_line("Nothing is wrong");
    } else {
        put_count(check.problems, "things are wrong. \"pc:repair\" may help");
    }
}

void command_check(const char *argument)
{
    const char *rest;
    uint32_t number;

    if (choose(argument, &number, &rest)) {
        show_check(number);
    }
}

void command_repair(const char *argument)
{
    struct pfs_check check;
    const char *rest;
    uint32_t number;

    if (!choose(argument, &number, &rest) || is_in_use(number)) {
        return;
    }
    const result_t result = work(number, do_repair, &check);
    put_result(result);
    if (result >= 0) {
        show_check(number);
    }
}

/* ---- Sync ---- */

static result_t do_sync(struct pfs *fs, struct pfs_device *device, void *argument)
{
    (void)fs;
    (void)argument;
    return device->sync(device) ? 0 : -FILING_DISC_ERROR;
}

void command_sync(const char *argument)
{
    (void)argument;
    for (uint32_t i = 0; i < MOST_DISCS; i++) {
        if (discs_pfs_device(i)) {
            put_result(discs_work(i, do_sync, 0));
        }
    }
}
