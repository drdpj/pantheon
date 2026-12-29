/* The check. It reads everything on a disc, and changes nothing:
     every block must have the checksum that its pointer says
     no block may belong to two things, and the map must have just those that are used
     the names in a directory must be good, and in order */
#include "pfs_visit.h"

/* Are the names good, and in order? Every block of the directory can be read. */
static bool are_names_good(struct pfs *fs, struct pfs_object *directory)
{
    struct pfs_entry last = {.name = ""};
    struct pfs_entry entry;

    for (uint32_t i = 0; i < directory->length; i++) {
        if (pfs_directory_get(fs, directory, i, &entry) < 0 || entry.name[0] == 0 ||
            entry.name[PFS_NAME_SIZE - 1] != 0 || entry.object.depth > PFS_LEVELS ||
            pfs_compare_names(last.name, entry.name) >= 0) {
            return false;
        }
        last = entry;
    }
    return true;
}

static result_t check_entry(struct pfs_visit *visit, struct pfs_entry *entry)
{
    struct pfs *fs = visit->fs;
    struct pfs_check *check = visit->check;

    if (entry->is_directory != 0) {
        check->directories++;
    } else {
        check->files++;
    }
    fs->damage = 0;
    if (pfs_visit_blocks(visit, entry) < 0 || fs->damage != 0) {
        pfs_visit_say(visit, "has blocks that can't be read, or that belong to something else");
    } else if (entry->is_directory != 0 && !are_names_good(fs, &entry->object)) {
        pfs_visit_say(visit, "has names that are wrong, or in the wrong order");
    }
    return 0;
}

/* Compares a part of the map with what has been marked. */
static result_t check_map(struct pfs_visit *visit, uint32_t end)
{
    struct pfs *fs = visit->fs;
    const uint32_t *marks = visit->check->marks;
    uint32_t missing = 0;
    uint32_t lost = 0;

    for (uint32_t block = visit->first_block; block < end; block++) {
        const uint32_t index = block - visit->first_block;
        const bool is_marked = (marks[index / 32] >> (index % 32) & 1) != 0;
        const bool is_ours = block < pfs_map_end(&fs->work);
        bool is_used = false;

        if (pfs_map_is_used(fs, block, &is_used) < 0) {
            visit->check->problems++;
            if (visit->check->say) {
                visit->check->say(visit->check, "", "the map can't be read");
            }
            return 0;
        }
        visit->check->blocks += is_used;
        missing += (is_marked || is_ours) && !is_used;
        lost += is_used && !is_marked && !is_ours;
    }
    if (missing + lost != 0) {
        visit->check->problems++;
        if (visit->check->say) {
            visit->check->say(visit->check, "",
                              missing != 0 ? "blocks that are in use are free in the map"
                                           : "blocks that aren't in use aren't free in the map");
        }
    }
    return 0;
}

result_t pfs_check(struct pfs *fs, struct pfs_check *check)
{
    static struct pfs_visit visit;
    const uint32_t some = check->marks_words * 32;
    const uint32_t end = fs->work.block_count;
    result_t result = 0;

    check->problems = 0;
    check->blocks = 0;
    visit.fs = fs;
    visit.check = check;
    for (uint32_t first = 0; first < end && result >= 0; first += some) {
        const uint32_t next = some < end - first ? first + some : end;

        check->files = 0;
        check->directories = 0;
        visit.first_block = first;
        visit.is_quiet = first != 0;
        bytes_clear((uint8_t *)check->marks, check->marks_words * 4);
        result = pfs_visit_all(&visit, check_entry);
        if (result >= 0) {
            result = check_map(&visit, next);
        }
        if (next == end) {
            break;
        }
    }
    if (check->blocks + fs->work.free_count != end && check->problems == 0) {
        check->problems++;
        if (check->say) {
            check->say(check, "", "the number of free blocks is wrong");
        }
    }
    return result;
}
