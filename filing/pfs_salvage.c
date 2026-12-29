/* Finding what is lost, for the repair: other copies of a block that can't be read, and what a disc
   without a summary was. */
#include "pfs_visit.h"

static struct pfs_visit *marking; /* it is told which blocks have been found */
static uint32_t newest_allowed;   /* so that this doesn't find what the repair itself has written */

/* ---- Looking for other copies ---- */

static bool is_wanted(const struct pfs_header *header, const struct pfs_header *wanted)
{
    return header->kind == wanted->kind && header->id == wanted->id &&
           header->level == wanted->level && header->number == wanted->number &&
           header->generation <= newest_allowed && pfs_is_good(header, (enum pfs_kind)wanted->kind);
}

/* What has been found before, or that there is nothing. The same block is often wanted many times,
   and looking through a whole disc takes long. */
enum {
    MOST_FOUND = 256,
};

static struct found {
    struct pfs_header wanted;
    uint32_t block; /* or 0 */
} found[MOST_FOUND];

static uint32_t found_count;

static struct found *find_found(const struct pfs_header *wanted)
{
    for (uint32_t i = 0; i < found_count && i < MOST_FOUND; i++) {
        const struct pfs_header *is = &found[i].wanted;

        if (is->kind == wanted->kind && is->id == wanted->id && is->level == wanted->level &&
            is->number == wanted->number) {
            return &found[i];
        }
    }
    return 0;
}

/* Looks through the whole disc for the newest copy of a block. Returns its number, or 0. */
static uint32_t search(struct pfs *fs, const struct pfs_header *wanted, void *memory)
{
    const struct pfs_header *header = memory;
    uint32_t newest = 0;
    uint32_t block = 0;

    for (uint32_t i = pfs_map_end(&fs->work); i < fs->work.block_count; i++) {
        if (fs->device->read(fs->device, i, memory) && header->magic == PFS_MAGIC &&
            header->generation >= newest && is_wanted(header, wanted)) {
            newest = header->generation;
            block = i;
        }
    }
    return block;
}

/* Finds the newest copy of a block, and puts it in "to". */
bool pfs_salvage(struct pfs *fs, const struct pfs_header *wanted, void *to)
{
    struct found *is = find_found(wanted);

    if (!is) {
        is = &found[found_count % MOST_FOUND];
        found_count++;
        is->wanted = *wanted;
        is->block = search(fs, wanted, to);
    }
    if (is->block == 0 || !fs->device->read(fs->device, is->block, to)) {
        return false;
    }
    (void)pfs_visit_mark(marking, is->block);
    return true;
}

/* ---- If there is no summary ---- */

/* Notes what a block says about the disc. */
static void learn(struct pfs_summary *summary, const struct pfs_header *header)
{
    const uint32_t entries = (header->number + 1) * PFS_ENTRIES;

    if (!pfs_is_good(header, PFS_LEAF) && !pfs_is_good(header, PFS_POINTERS)) {
        return;
    }
    if (header->generation > summary->header.generation) {
        summary->header.generation = header->generation;
    }
    if (header->id >= summary->next_id) {
        summary->next_id = header->id + 1;
    }
    if (header->kind == PFS_LEAF && header->id == PFS_ROOT_ID && entries > summary->root.length) {
        summary->root.length = entries;
    }
}

/* Makes a summary from the other blocks. It has as many names in the root as there could be. */
result_t pfs_salvage_summary(struct pfs *fs, struct pfs_device *device)
{
    struct pfs_summary *summary = &fs->now;
    const result_t result = pfs_make_summary(summary, device->block_count);

    if (result < 0) {
        return result;
    }
    for (uint32_t block = pfs_map_end(summary); block < summary->block_count; block++) {
        if (device->read(device, block, fs->data)) {
            learn(summary, (const struct pfs_header *)(const void *)fs->data);
        }
    }
    if (summary->next_id == PFS_ROOT_ID + 1 && summary->root.length == 0) {
        return -FILING_BAD_MAP; /* it has never been one of these discs */
    }
    while (pfs_tree_count(pfs_directory_blocks(summary->root.length), summary->root.depth) > 1) {
        summary->root.depth++;
    }
    fs->other = *summary;
    fs->place = 0;
    pfs_cancel(fs);
    return 0;
}

void pfs_salvage_start(const struct pfs *fs, struct pfs_visit *visit)
{
    found_count = 0;
    marking = visit;
    newest_allowed = fs->now.header.generation;
}
