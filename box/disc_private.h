/* What discs.c and disc_volume.c share. */
#ifndef DISC_PRIVATE_H
#define DISC_PRIVATE_H

#include "../../decompile/disc/adfs.h"
#include "../../decompile/disc/fat.h"
#include "../../decompile/disc/filing_device.h"
#include "../../decompile/system/system.h"
#include "../shared/calls.h"
#include "discs.h"

struct disc {
    struct volume shared; /* first: what Panos has, whose procedures take the lock */
    struct volume *own;   /* one of the two below, or null if there is no disc of a known kind */
    struct block_device *device;
    const char *kind;
    struct adfs adfs;
    struct fat fat;
    struct pfs pfs;
    struct pfs_place place; /* where "pfs" is, or would be */
};

/* After the machine's own discs, these are for those that are parts of them. */
enum {
    ADFS_FILE = HARDWARE_MOST_DISCS,
    PFS_FILE,
    PFS_PART,
};

extern struct disc discs[MOST_DISCS];

/* Waits for the lock. If another box has changed something, every filing system starts again. */
void discs_lock(void);
/* Says whether anything has been changed. Returns "result". */
result_t discs_unlock(bool changed, result_t result);

/* Asks the kernel about an open file: one of the calls CALL_FILE_. */
int32_t disc_ask_about(enum call call, struct volume *volume, const char *path, bool writes);
extern const struct filing_system discs_with_lock;

#endif
