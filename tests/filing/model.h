/* What should be on a disc, for the tests of the filing system. */
#ifndef MODEL_H
#define MODEL_H

#include "../../filing/pfs.h"

enum {
    MODEL_FILES = 300,
    MODEL_PATH = 200,
};

struct model_file {
    char path[MODEL_PATH]; /* from "$", as it was first written */
    struct file is;
    uint8_t *data;
};

struct model {
    struct model_file files[MODEL_FILES];
    uint32_t count;
};

/* Does something at random to the disc and the model. Ends the program if the disc's answer isn't
   what it should be. "largest" is for the length of files. */
void model_step(struct model *model, struct pfs *fs, uint32_t largest);
/* A number that is the same if two discs, or a disc and a model, have the same files. */
uint64_t model_sum(const struct model *model);
uint64_t disc_sum(struct pfs *fs);
/* How many of the model's files aren't on the disc as they should be. */
uint32_t model_differences(const struct model *model, struct pfs *fs);
void model_end(struct model *model);

/* For model_step.c. Capitals don't matter in any of these. */
bool model_is_same(const char *a, const char *b);
struct model_file *model_find(struct model *model, const char *path);
bool model_is_inside(const char *path, const char *directory);
bool model_has_parent(struct model *model, const char *path); /* one that is a directory */
bool model_is_empty(const struct model *model, const char *path);
_Noreturn void give_up(const char *what, const char *path);

#endif
