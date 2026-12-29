/* What the files of the filing system share. */
#ifndef PFS_PRIVATE_H
#define PFS_PRIVATE_H

#include "pfs.h"

enum {
    PFS_MAGIC = 0x31534650, /* "PFS1" */
    PFS_VERSION = 1,
    PFS_ROOT_ID = 1,
    /* Block 0 is left for whatever starts the computer. */
    PFS_SUMMARIES = 1, /* two blocks */
    PFS_MAPS = 3,      /* three for each part of the map */
    PFS_MAP_PLACES = 3,
    PFS_LEAST_BLOCKS = 16,
    PFS_DEEPEST = 48, /* directories inside each other */
};

static const uint32_t PFS_NONE = UINT32_MAX;

enum pfs_kind {
    PFS_SUMMARY = 1,
    PFS_MAP = 2,
    PFS_POINTERS = 3,
    PFS_LEAF = 4,
};

/* ---- pfs_block.c ---- */

uint32_t pfs_sum(const void *data);
/* Fills in the rest of a header, once the block is ready. */
void pfs_seal(const struct pfs *fs, struct pfs_header *header, enum pfs_kind kind);
/* Is this a whole block of ours? */
bool pfs_is_good(const struct pfs_header *header, enum pfs_kind kind);
/* Reads a block of pointers or of a directory. "wanted" says what it should be. Fails if it isn't
   that, unless the repair finds something. "from" is changed to where that was, or to none. */
result_t pfs_read_block(struct pfs *fs, struct pfs_pointer *from, const struct pfs_header *wanted,
                        void *to);
/* Reads a block of a file. */
result_t pfs_read_data(struct pfs *fs, const struct pfs_pointer *from, void *to);
/* Writes a block in a free place, which is put in "to". */
result_t pfs_write_data(struct pfs *fs, struct pfs_pointer *to, const void *data);
result_t pfs_write_block(struct pfs *fs, struct pfs_pointer *to, struct pfs_header *header,
                         enum pfs_kind kind);

/* ---- pfs_map.c ---- */

/* Finds a free block, and marks it as used. */
result_t pfs_map_allocate(struct pfs *fs, uint32_t *block);
/* The block isn't needed any more. It isn't used again until later changes. */
result_t pfs_map_release(struct pfs *fs, uint32_t block);
/* Writes what has been changed. */
result_t pfs_map_save(struct pfs *fs);
uint32_t pfs_map_place(const struct pfs_summary *summary, uint32_t number);
void pfs_map_set_place(struct pfs_summary *summary, uint32_t number, uint32_t place);
/* The block for a part of the map. */
uint32_t pfs_map_block(const struct pfs_summary *summary, uint32_t number);
/* Is this block in use, as far as the change goes? */
result_t pfs_map_is_used(struct pfs *fs, uint32_t block, bool *is_used);
/* The first block after the map. */
uint32_t pfs_map_end(const struct pfs_summary *summary);

/* ---- pfs_change.c ---- */

/* Forgets a change that isn't finished. */
void pfs_cancel(struct pfs *fs);
/* Makes the change the truth. */
result_t pfs_commit(struct pfs *fs);
/* Ends a change: commits it if "result" is good, and otherwise cancels it. Returns the result. */
result_t pfs_end(struct pfs *fs, result_t result);
/* Makes the change that "make" is for. If the disc is full, tries again once the blocks that the
   last changes gave back can be used. */
/* Writes everything, and lets the blocks be used again that the last changes gave back. */
result_t pfs_settle(struct pfs *fs);
/* The last few free blocks are only for changes such as deleting, or a full disc could never be
   anything else: those need some blocks before they give any back. */
typedef result_t (*pfs_change_t)(struct pfs *fs, const void *arguments);
result_t pfs_change(struct pfs *fs, pfs_change_t make, const void *arguments, bool may_use_last);

/* ---- pfs_tree.c: the blocks of an object ---- */

/* How many blocks an object has at a level, if it has some number of blocks of data. */
uint32_t pfs_tree_count(uint32_t blocks, uint32_t level);
/* Gets the pointer to one. Level 0 has the data. */
result_t pfs_tree_get(struct pfs *fs, struct pfs_object *object, uint32_t level, uint32_t number,
                      struct pfs_pointer *pointer);
/* Changes the pointer to a block of data. Then pfs_tree_finish must be called before the object is
   used for anything else. */
result_t pfs_tree_set(struct pfs *fs, struct pfs_object *object, uint32_t number,
                      const struct pfs_pointer *pointer);
result_t pfs_tree_finish(struct pfs *fs);
/* Gives back every block after the first "blocks" of data. */
result_t pfs_tree_cut(struct pfs *fs, struct pfs_object *object, uint32_t old_blocks,
                      uint32_t blocks);

/* ---- pfs_directory.c ---- */

uint32_t pfs_directory_blocks(uint32_t entries);
result_t pfs_directory_read_leaf(struct pfs *fs, struct pfs_object *directory, uint32_t number);
result_t pfs_directory_get(struct pfs *fs, struct pfs_object *directory, uint32_t index,
                           struct pfs_entry *entry);
/* Finds a name. Returns 1 if it is there, and 0 if not. "index" is where it is, or should go. */
result_t pfs_directory_find(struct pfs *fs, struct pfs_object *directory, const char *name,
                            uint32_t *index, struct pfs_entry *entry);
result_t pfs_directory_insert(struct pfs *fs, struct pfs_object *directory, uint32_t index,
                              const struct pfs_entry *entry);
result_t pfs_directory_remove(struct pfs *fs, struct pfs_object *directory, uint32_t index);
result_t pfs_directory_replace(struct pfs *fs, struct pfs_object *directory, uint32_t index,
                               const struct pfs_entry *entry);
int pfs_compare_names(const char *a, const char *b);

/* ---- pfs_path.c ---- */

/* The way from the root to a file. Each step is a directory, and where in it the next one is. */
struct pfs_walk {
    uint32_t count; /* of steps */

    struct {
        struct pfs_object directory;
        uint32_t index;
    } steps[PFS_DEEPEST];

    bool is_found;
    bool is_root;           /* the path is only "$" */
    struct pfs_entry entry; /* the file. If it isn't there, only its name */
};

/* Finds a file, or the place in its directory where it would be. Fails if there is no such
   directory. */
result_t pfs_walk(struct pfs *fs, const char *path, struct pfs_walk *walk);
/* The same, but fails if the file isn't there. */
result_t pfs_find(struct pfs *fs, const char *path, struct pfs_walk *walk);
/* The last directory of a walk has been changed, so everything on the way to it must be too. */
result_t pfs_update(struct pfs *fs, struct pfs_walk *walk);

/* ---- pfs_file.c and pfs_change_file.c ---- */

uint32_t pfs_file_blocks(uint32_t length);
result_t pfs_save(struct volume *volume, const char *path, const struct file *file,
                  const void *data);
result_t pfs_write(struct volume *volume, const char *path, uint32_t from, uint32_t length,
                   const void *data);
result_t pfs_set(struct volume *volume, const char *path, const struct file *file);
result_t pfs_remove(struct volume *volume, const char *path);
result_t pfs_rename(struct volume *volume, const char *from, const char *to);
result_t pfs_make_directory(struct volume *volume, const char *path);

/* ---- pfs_format.c ---- */

/* Makes a summary for an empty disc of this size, without its root. */
result_t pfs_make_summary(struct pfs_summary *summary, uint32_t block_count);
/* Has every part of the map say that only these are used: what the map itself and the summaries
   need, and what "marks" has from a block on. */
result_t pfs_write_map(struct pfs *fs, uint32_t number, const uint32_t *marks);

#endif
