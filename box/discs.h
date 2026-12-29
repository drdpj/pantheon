/* What the files about discs share, for Pantheon's own filing system. */
#ifndef DISCS_H
#define DISCS_H

#include "../../decompile/disc/file_disc.h"
#include "../filing/pfs.h"

/* ---- pfs_place.c: where such a disc is ---- */

/* The kernel keeps its pages in memory, and writes them later. */
struct pfs_place {
    struct pfs_device device; /* first, so that a pointer to one is a pointer to the other */
    uint32_t drive;
    uint32_t start;               /* the first of the drive's blocks, */
    const struct file_disc *file; /* or the file that it is in, or null */
};

void pfs_place_whole(struct pfs_place *place, uint32_t drive, const struct block_device *device);
/* Looks for a part of the drive that is for Pantheon. Returns false if there is none. */
bool pfs_place_in_part(struct pfs_place *place, uint32_t drive, struct block_device *device);
/* If the file is in pieces that this can't use, the place has no blocks. */
void pfs_place_in_file(struct pfs_place *place, uint32_t drive, const struct file_disc *file);

/* ---- discs.c ---- */

/* The place of a disc that is of this kind, or of none. Null if it has something else on it. */
struct pfs_device *discs_pfs_device(uint32_t number);
uint32_t discs_size(uint32_t number); /* in blocks of 512 bytes */
/* Does another box have a file on it open? */
bool discs_is_in_use(uint32_t number);
/* Does something with one of those, while no other box can use the discs. */
typedef result_t (*discs_work_t)(struct pfs *fs, struct pfs_device *device, void *argument);
result_t discs_work(uint32_t number, discs_work_t work, void *argument);

/* ---- pfs_commands.c ---- */

void command_show_discs(const char *argument);
void command_format(const char *argument);
void command_check(const char *argument);
void command_repair(const char *argument);
void command_sync(const char *argument);

/* ---- box_commands.c ---- */

void box_commands_start(void);

#endif
