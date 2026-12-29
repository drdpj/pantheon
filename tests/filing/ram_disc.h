/* A disc in memory, for the tests of the filing system. It keeps what is written for a while, as
   the kernel does, and can lose its power at any moment. */
#ifndef RAM_DISC_H
#define RAM_DISC_H

#include "../../filing/pfs.h"

struct ram_disc {
    struct pfs_device device; /* first, so that a pointer to one is a pointer to the other */
    uint8_t **on_disc;        /* a block each, or null for zeros */
    uint8_t **kept;           /* what hasn't been written yet, or null */
    uint32_t reads;           /* that weren't of something kept */
    uint32_t writes;          /* blocks that really went to the disc */
    uint32_t steps;           /* everything that has been asked for */
    uint32_t cut_at;          /* the step at which the power goes, or 0 */
    struct ram_disc *cut;     /* what the disc had then */
    bool is_calm;             /* it only writes when it is told to */
};

uint32_t random_below(uint32_t limit);
void random_start(uint32_t seed);

void ram_disc_start(struct ram_disc *disc, uint32_t block_count);
void ram_disc_end(struct ram_disc *disc);
/* Makes "to" what would be on the disc if the power went now. */
void ram_disc_cut(const struct ram_disc *disc, struct ram_disc *to);
/* Writes some of what is kept, as the kernel may at any time. */
void ram_disc_write_some(struct ram_disc *disc);
void ram_disc_copy(const struct ram_disc *disc, struct ram_disc *to);

#endif
