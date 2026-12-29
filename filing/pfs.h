/* Pantheon's own filing system. docs/filing.md explains the layout and why it is like this.

   Nothing that is in use on the disc is ever written over. A change goes in free blocks, and then
   one block, the summary, makes it the truth. So whenever the power goes, the disc has either all
   of a change or none of it. Every block has a checksum, which is kept with whatever points to it.

   This gives the procedures of the port's disc/filing.h. Names can have 63 characters, and capitals
   don't matter when a file is looked for. */
#ifndef PFS_H
#define PFS_H

#include "../../decompile/disc/filing.h"

enum {
    PFS_BLOCK_SIZE = 4096,
    PFS_BLOCK_WORDS = PFS_BLOCK_SIZE / 4,
    PFS_LEVELS = 3, /* of pointers above a file's data, at most */
    PFS_NAME_SIZE = 64,
};

/* ---- What it is on ---- */

/* Something with blocks of PFS_BLOCK_SIZE. It may keep what is written for a while, and write it
   later, in any order. But a block that is written with "is_summary" must only go to the disc after
   everything that was written before it. */
struct pfs_device {
    uint32_t block_count;
    /* They return false if the disc fails. */
    bool (*read)(struct pfs_device *device, uint32_t block, void *to);
    bool (*write)(struct pfs_device *device, uint32_t block, const void *from, bool is_summary);
    /* Has what was last written to a block reached the disc? */
    bool (*is_written)(struct pfs_device *device, uint32_t block);
    /* What was written to this block will never be read, so it needn't reach the disc. */
    void (*forget)(struct pfs_device *device, uint32_t block);
    /* Writes everything that has been kept. */
    bool (*sync)(struct pfs_device *device);
};

/* ---- What is on the disc ---- */

/* Where a block is, and what its checksum must be. Block 0 means that there is none, and what would
   be in it is zeros. */
struct pfs_pointer {
    uint32_t block;
    uint32_t sum;
};

/* The contents of a file or directory. If it has more than one block, "root" leads to a block of
   pointers, and "depth" is how many levels of those there are. */
struct pfs_object {
    uint32_t id;     /* no other ever has this number */
    uint32_t length; /* bytes, or for a directory how many entries it has */
    uint32_t depth;
    struct pfs_pointer root;
};

/* What every block begins with, but those with a file's data. So the repair can recognise them. */
struct pfs_header {
    uint32_t magic;
    uint32_t kind; /* enum pfs_kind */
    uint32_t id;   /* of the object that it is a part of */
    uint32_t level;
    uint32_t number; /* which of the blocks at that level */
    uint32_t count;  /* of entries */
    uint32_t generation;
    uint32_t sum; /* of all the words before and after this one */
};

struct pfs_entry {
    char name[PFS_NAME_SIZE]; /* with zeros after it */
    uint32_t load;
    uint32_t execute;
    uint32_t attributes;
    uint32_t is_directory;
    struct pfs_object object;
    uint32_t spare[7];
};

enum {
    PFS_FAN = (PFS_BLOCK_SIZE - 32) / 8, /* pointers in a block */
    PFS_ENTRIES = 31,                    /* in a block of a directory */
    PFS_MAP_WORDS = PFS_BLOCK_WORDS - 8,
    PFS_MAP_BITS = PFS_MAP_WORDS * 32,
    PFS_MOST_MAPS = (PFS_BLOCK_SIZE - 128) * 4,
};

struct pfs_pointers {
    struct pfs_header header;
    struct pfs_pointer pointers[PFS_FAN];
};

/* A block of a directory. All but the last are full, and the names are in order. */
struct pfs_leaf {
    struct pfs_header header;
    struct pfs_entry entries[PFS_ENTRIES];
    uint32_t spare[24];
};

/* A part of the map, with a bit for each block that is in use. */
struct pfs_map {
    struct pfs_header header;
    uint32_t words[PFS_MAP_WORDS];
};

/* The truth about the disc. There are two of these, and the newer good one counts. */
struct pfs_summary {
    struct pfs_header header;
    uint32_t version;
    uint32_t block_count;
    uint32_t map_count;
    uint32_t next_id;
    uint32_t next_block; /* where to begin to look for a free one */
    uint32_t free_count;
    struct pfs_object root;
    uint32_t spare[13];
    uint8_t places[PFS_BLOCK_SIZE - 128]; /* which of its three places each map is in: 2 bits */
};

/* ---- What is in memory ---- */

/* A block of pointers that was read, or is being changed. */
struct pfs_level {
    bool is_loaded;
    bool is_changed;
    uint32_t number;
    struct pfs_pointer from; /* where it was read from */
    struct pfs_pointers block;
};

/* The part of the map that is being used, as three summaries have it. */
struct pfs_map_cache {
    uint32_t number; /* or PFS_NONE */
    bool is_changed;
    struct pfs_map work;
    struct pfs_map now;
    struct pfs_map other;
};

enum {
    PFS_MOST_FORGOTTEN = 128,
};

struct pfs {
    struct volume volume; /* first, so that a pointer to one is a pointer to the other */
    struct pfs_device *device;
    uint32_t place;           /* which of the two summaries is "now" */
    struct pfs_summary now;   /* the newest that is complete */
    struct pfs_summary other; /* the one before, whose blocks aren't used again yet either */
    struct pfs_summary work;  /* what the change that is being made will leave */
    struct pfs_map_cache map;
    struct pfs_object *changing;             /* whose pointers are being changed, or null */
    struct pfs_level levels[PFS_LEVELS + 1]; /* 0 isn't used, as the data is there */
    struct pfs_pointer leaf_from;            /* where the next was read from */
    struct pfs_leaf leaf;
    uint32_t data[PFS_BLOCK_WORDS];
    uint32_t forgotten[PFS_MOST_FORGOTTEN]; /* blocks that nothing needs once the change is made */
    uint32_t forgotten_count;
    bool may_use_last; /* the change may take the last free blocks, which others must leave */
    /* Only the repair sets this. It finds another copy of a block that can't be read, and puts it
       in "to". Then "damage" counts what was wrong. */
    bool (*salvage)(struct pfs *fs, const struct pfs_header *wanted, void *to);
    uint32_t damage;
};

/* ---- Procedures ---- */

extern const struct filing_system pfs_system;

/* Returns an error if this isn't one of these discs. This also makes a volume that is open forget
   what it knew, after something else has changed the disc. */
result_t pfs_open(struct pfs *fs, struct pfs_device *device);

/* pfs_format.c: makes an empty disc. All that was there is lost. "fs" is then open. */
result_t pfs_format(struct pfs *fs, struct pfs_device *device);

/* pfs_check.c */

/* What a check has found, or the result of a repair. */
struct pfs_check {
    /* Called for each thing that is wrong. "path" can be empty. */
    void (*say)(const struct pfs_check *check, const char *path, const char *what);
    /* Memory that the check can use: a bit for each block, as far as it goes. With less than that
       the check goes through the disc several times. */
    uint32_t *marks;
    uint32_t marks_words;

    uint32_t problems;
    uint32_t files;
    uint32_t directories;
    uint32_t blocks; /* in use */
};

/* Reads everything on a disc, and changes nothing. */
result_t pfs_check(struct pfs *fs, struct pfs_check *check);
/* pfs_repair.c: puts right what can be, even if the disc can't be opened. Call pfs_check after it,
   which should find nothing. */
result_t pfs_repair(struct pfs *fs, struct pfs_device *device, struct pfs_check *check);

#endif
