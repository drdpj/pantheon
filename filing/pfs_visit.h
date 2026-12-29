/* Going through everything on a disc, for the check and the repair. */
#ifndef PFS_VISIT_H
#define PFS_VISIT_H

#include "pfs_private.h"

enum {
    PFS_PATH_SIZE = 512,
    PFS_MOST_SHARED = 64,
};

/* A place in the tree of directories. */
struct pfs_visit {
    struct pfs *fs;
    struct pfs_check *check;
    struct pfs_walk walk;
    uint32_t first_block; /* the blocks that "marks" has now begin with this one */
    bool is_quiet;        /* what is wrong has been said already */
    /* The blocks of the last entry that were marked already. If there are more than there is room
       for, the count says so. */
    uint32_t shared[PFS_MOST_SHARED];
    uint32_t shared_count;
};

/* What is done to each file and directory. The walk leads to it. */
typedef result_t (*pfs_visitor_t)(struct pfs_visit *visit, struct pfs_entry *entry);

/* Calls a procedure for everything, a directory before what is in it. The procedure may change the
   entry's object, and then the visit goes on with that. */
result_t pfs_visit_all(struct pfs_visit *visit, pfs_visitor_t visitor);
/* Says that something is wrong with what the walk leads to. */
void pfs_visit_say(struct pfs_visit *visit, const char *what);
/* Marks a block. Returns false if it was marked already, or isn't on the disc. */
bool pfs_visit_mark(const struct pfs_visit *visit, uint32_t block);
/* Marks all the blocks of an entry, and reads them. fs->damage has how many are wrong. */
result_t pfs_visit_blocks(struct pfs_visit *visit, struct pfs_entry *entry);
uint32_t pfs_visit_block_count(const struct pfs_entry *entry);

/* ---- pfs_salvage.c ---- */

/* Forgets what was found before. From now on, what is found is marked by this visit, and has to be
   at least as old as the disc is now. */
void pfs_salvage_start(const struct pfs *fs, struct pfs_visit *visit);
/* Finds the newest copy of a block, and puts it in "to". pfs.h has this as "salvage". */
bool pfs_salvage(struct pfs *fs, const struct pfs_header *wanted, void *to);
/* Makes fs->now from the other blocks of a disc that has no good summary. It has as many names in
   the root as there could be. */
result_t pfs_salvage_summary(struct pfs *fs, struct pfs_device *device);

#endif
