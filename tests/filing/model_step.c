/* Random changes to a disc, and to the model of it. model.h describes this. */
#include "model.h"
#include "ram_disc.h"
#include <stdio.h>
#include <stdlib.h>
#include <string.h>

/* ---- Changing the model ---- */

static struct model_file *add(struct model *model, const char *path)
{
    const struct model_file empty = {.data = 0};

    if (model->count == MODEL_FILES) {
        give_up("the model is full", path);
    }
    struct model_file *file = &model->files[model->count];
    model->count++;
    *file = empty;
    (void)snprintf(file->path, sizeof file->path, "%s", path);
    return file;
}

static void take_out(struct model *model, struct model_file *file)
{
    free(file->data);
    model->count--;
    *file = model->files[model->count];
}

/* Something that is already there keeps the capitals of its name, and so do the directories. */
static void real_path(struct model *model, char *path)
{
    char inner[MODEL_PATH];

    for (size_t i = 2; i <= strlen(path); i++) {
        if (path[i] != '.' && path[i] != 0) {
            continue;
        }
        (void)snprintf(inner, sizeof inner, "%.*s", (int)i, path);
        const struct model_file *file = model_find(model, inner);
        if (file) {
            (void)memcpy(path, file->path, i);
        }
    }
}

/* ---- Random things ---- */

static void random_path(struct model *model, char *path)
{
    static const char *names[] = {
        "a",       "B",    "Hello/mod", "Src", "x!y",
        "Library", "temp", "ABC",       "aBd", "much-longer than the others"};
    const uint32_t which = random_below(model->count + 1);
    char directory[MODEL_PATH] = "$";

    if (which < model->count && random_below(2) == 0) {
        (void)snprintf(path, MODEL_PATH, "%s", model->files[which].path);
        if (random_below(4) == 0) {
            path[strlen(path) - 1] = bytes_capital(path[strlen(path) - 1]);
        }
        return;
    }
    if (which < model->count && model->files[which].is.is_directory &&
        strlen(model->files[which].path) < MODEL_PATH / 2) {
        (void)snprintf(directory, sizeof directory, "%s", model->files[which].path);
    }
    if (random_below(3) == 0) {
        (void)snprintf(path, MODEL_PATH, "%s.f%u", directory, random_below(60));
    } else {
        (void)snprintf(path, MODEL_PATH, "%s.%s", directory,
                       names[random_below(sizeof names / sizeof *names)]);
    }
}

static uint32_t random_length(uint32_t largest)
{
    switch (random_below(5)) {
    case 0:
        return random_below(3);
    case 1:
        return random_below(3) * PFS_BLOCK_SIZE;
    case 2:
        return random_below(largest);
    default:
        return random_below(20000 < largest ? 20000 : largest);
    }
}

static uint8_t *random_data(uint32_t length)
{
    uint8_t *data = malloc((size_t)length + 1);
    uint32_t value = random_below(UINT32_MAX);

    for (uint32_t i = 0; i < length; i++) {
        value = (value * 1103515245) + 12345;
        data[i] = (uint8_t)(value >> 16);
    }
    return data;
}

/* ---- Changing both ---- */

/* Compares an answer with whether there should be an error. The disc may be full, but it must
   always be possible to delete something. */
static bool is_done(result_t result, bool should_work, const char *what, const char *path)
{
    if (result == -FILING_DISC_FULL && strcmp(what, "remove") != 0) {
        return false;
    }
    if ((result >= 0) != should_work) {
        printf("%s gave %d\n", what, result);
        give_up(what, path);
    }
    return should_work;
}

static void step_save(struct model *model, struct pfs *fs, char *path, uint32_t largest)
{
    struct model_file *old = model_find(model, path);
    const bool works = model_has_parent(model, path) &&
                       (!old || (!old->is.is_directory && (old->is.attributes & FILE_LOCKED) == 0));
    const struct file file = {
        .load = random_below(1000),
        .execute = random_below(1000),
        .length = random_length(largest),
        .attributes = random_below(20) == 0 ? 7 : 3,
    };
    uint8_t *data = random_data(file.length);

    if (!is_done(fs->volume.system->save(&fs->volume, path, &file, data), works, "save", path)) {
        free(data);
        return;
    }
    if (!old) {
        real_path(model, path);
        old = add(model, path);
    }
    free(old->data);
    old->data = data;
    old->is = file;
}

static void step_write(struct model *model, struct pfs *fs, const char *path, uint32_t largest)
{
    struct model_file *file = model_find(model, path);
    const uint32_t from = file ? random_below(file->is.length + 1) : 0;
    const uint32_t length = random_length(largest / 2 + 1);
    uint8_t *data = random_data(length);
    const bool works = file && !file->is.is_directory && (file->is.attributes & FILE_LOCKED) == 0;

    if (is_done(fs->volume.system->write(&fs->volume, path, from, length, data), works, "write",
                path)) {
        if (from + length > file->is.length) {
            file->data = realloc(file->data, (size_t)from + length + 1);
            file->is.length = from + length;
        }
        (void)memcpy(file->data + from, data, length);
    }
    free(data);
}

static void step_set(struct model *model, struct pfs *fs, const char *path)
{
    struct model_file *file = model_find(model, path);
    const struct file new = {
        .load = random_below(1000),
        .execute = random_below(1000),
        .attributes = 3,
    };

    if (is_done(fs->volume.system->set(&fs->volume, path, &new), file, "set", path)) {
        file->is.load = new.load;
        file->is.execute = new.execute;
        file->is.attributes = new.attributes;
    }
}

static void step_remove(struct model *model, struct pfs *fs, const char *path)
{
    struct model_file *file = model_find(model, path);
    const bool works =
        file && (file->is.attributes & FILE_LOCKED) == 0 && model_is_empty(model, path);

    if (is_done(fs->volume.system->remove(&fs->volume, path), works, "remove", path)) {
        take_out(model, file);
    }
}

static void step_make_directory(struct model *model, struct pfs *fs, char *path)
{
    const bool works = model_has_parent(model, path) && !model_find(model, path);

    if (is_done(fs->volume.system->make_directory(&fs->volume, path), works, "mkdir", path)) {
        real_path(model, path);
        struct model_file *file = add(model, path);
        file->is.is_directory = true;
        file->is.attributes = 3;
    }
}

static void step_rename(struct model *model, struct pfs *fs, char *path)
{
    char new_path[MODEL_PATH];
    char moved[2 * MODEL_PATH];

    random_path(model, new_path);
    const struct model_file *file = model_find(model, path);
    const struct model_file *other = model_find(model, new_path);
    const bool works = file && (file->is.attributes & FILE_LOCKED) == 0 &&
                       model_has_parent(model, new_path) && (!other || other == file) &&
                       !(file->is.is_directory && model_is_inside(new_path, path));
    if (!is_done(fs->volume.system->rename(&fs->volume, path, new_path), works, "rename", path)) {
        return;
    }
    /* The last name is new, but the directories have the capitals that they had. */
    char *last = strrchr(new_path, '.');
    char name[MODEL_PATH];
    (void)snprintf(name, sizeof name, "%s", last);
    *last = 0;
    real_path(model, new_path);
    (void)snprintf(moved, sizeof moved, "%s%s", new_path, name);
    const size_t old_length = strlen(path);
    char old_path[MODEL_PATH];
    (void)snprintf(old_path, sizeof old_path, "%s", path);
    for (uint32_t i = 0; i < model->count; i++) {
        char *is = model->files[i].path;

        if (model_is_same(is, old_path) || model_is_inside(is, old_path)) {
            char whole[3 * MODEL_PATH];

            (void)snprintf(whole, sizeof whole, "%s%s", moved, is + old_length);
            if (strlen(whole) >= MODEL_PATH) {
                give_up("the path is too long for this test", whole);
            }
            (void)memcpy(is, whole, strlen(whole) + 1);
        }
    }
}

void model_step(struct model *model, struct pfs *fs, uint32_t largest)
{
    char path[MODEL_PATH];
    const uint32_t kind = random_below(16);
    const bool is_many = model->count > MODEL_FILES * 3 / 4;

    random_path(model, path);
    if (kind < 6 && !is_many) {
        step_save(model, fs, path, largest);
    } else if (kind < 9) {
        step_write(model, fs, path, largest);
    } else if (kind == 9) {
        step_set(model, fs, path);
    } else if (kind < 12 && !is_many) {
        step_make_directory(model, fs, path);
    } else if (kind < 14) {
        step_rename(model, fs, path);
    } else {
        step_remove(model, fs, path);
    }
}

void model_end(struct model *model)
{
    while (model->count != 0) {
        take_out(model, model->files);
    }
}
