/* What should be on a disc, and comparing the two. model.h describes this. */
#include "model.h"
#include "ram_disc.h"
#include <stdio.h>
#include <stdlib.h>
#include <string.h>

void give_up(const char *what, const char *path)
{
    printf("FAILED: %s: %s\n", what, path);
    exit(EXIT_FAILURE);
}

/* ---- Finding things ---- */

bool model_is_same(const char *a, const char *b)
{
    while (*a && bytes_capital(*a) == bytes_capital(*b)) {
        a++;
        b++;
    }
    return *a == *b;
}

struct model_file *model_find(struct model *model, const char *path)
{
    for (uint32_t i = 0; i < model->count; i++) {
        if (model_is_same(model->files[i].path, path)) {
            return &model->files[i];
        }
    }
    return 0;
}

bool model_is_inside(const char *path, const char *directory)
{
    char start[MODEL_PATH];
    const size_t length = strlen(directory);

    if (strlen(path) <= length || path[length] != '.') {
        return false;
    }
    (void)snprintf(start, sizeof start, "%.*s", (int)length, path);
    return model_is_same(start, directory);
}

static bool is_directory(struct model *model, const char *path)
{
    const struct model_file *file = model_find(model, path);

    return strcmp(path, "$") == 0 || (file && file->is.is_directory);
}

bool model_has_parent(struct model *model, const char *path)
{
    char parent[MODEL_PATH];

    (void)snprintf(parent, sizeof parent, "%s", path);
    *strrchr(parent, '.') = 0;
    return is_directory(model, parent);
}

bool model_is_empty(const struct model *model, const char *path)
{
    for (uint32_t i = 0; i < model->count; i++) {
        if (model_is_inside(model->files[i].path, path)) {
            return false;
        }
    }
    return true;
}

/* ---- Sums ---- */

static uint64_t mix(uint64_t sum, const void *data, size_t length)
{
    const uint8_t *bytes = data;

    for (size_t i = 0; i < length; i++) {
        sum = (sum ^ bytes[i]) * 1099511628211u;
    }
    return sum;
}

static uint64_t sum_file(const char *path, const struct file *file, const uint8_t *data)
{
    const uint32_t numbers[] = {file->load, file->execute, file->attributes, file->is_directory,
                                file->length};
    uint64_t sum = mix(14695981039346656037u, path, strlen(path));

    sum = mix(sum, numbers, sizeof numbers);
    return file->length != 0 ? mix(sum, data, file->length) : sum;
}

uint64_t model_sum(const struct model *model)
{
    uint64_t sum = 0;

    for (uint32_t i = 0; i < model->count; i++) {
        sum += sum_file(model->files[i].path, &model->files[i].is, model->files[i].data);
    }
    return sum;
}

/* NOLINTNEXTLINE(misc-no-recursion) */
static uint64_t sum_directory(struct pfs *fs, const char *path)
{
    const struct filing_system *system = fs->volume.system;
    struct file file;
    uint64_t sum = 0;
    result_t result = system->list(&fs->volume, path, 0, &file);

    for (uint32_t i = 1; result > 0; i++) {
        char inner[MODEL_PATH];
        uint8_t *data = malloc((size_t)file.length + 1);

        (void)snprintf(inner, sizeof inner, "%s.%s", path, file.name);
        if (file.length != 0 && system->read(&fs->volume, inner, 0, file.length, data) < 0) {
            give_up("it can't be read", inner);
        }
        sum += sum_file(inner, &file, data);
        free(data);
        if (file.is_directory) {
            sum += sum_directory(fs, inner);
        }
        result = system->list(&fs->volume, path, i, &file);
    }
    if (result < 0) {
        give_up("it can't be listed", path);
    }
    return sum;
}

uint64_t disc_sum(struct pfs *fs)
{
    return sum_directory(fs, "$");
}

uint32_t model_differences(const struct model *model, struct pfs *fs)
{
    const struct filing_system *system = fs->volume.system;
    uint32_t count = 0;

    for (uint32_t i = 0; i < model->count; i++) {
        const struct model_file *want = &model->files[i];
        uint8_t *data = malloc((size_t)want->is.length + 1);
        struct file file;

        if (system->find(&fs->volume, want->path, &file) < 0 || file.length != want->is.length ||
            file.load != want->is.load ||
            (file.length != 0 && (system->read(&fs->volume, want->path, 0, file.length, data) < 0 ||
                                  memcmp(data, want->data, file.length) != 0))) {
            count++;
        }
        free(data);
    }
    return count;
}
