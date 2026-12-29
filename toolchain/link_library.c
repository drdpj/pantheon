/* Object files, and libraries of them.

   A library has a word that says what it is, the number of objects, and the size of each. Then come
   the objects themselves. */
#include "linker.h"

#include <stdlib.h>
#include <string.h>

enum {
    LIBRARY_MAGIC = 0x42494C50, /* "PLIB" */
    LIBRARY_HEADER = 8,
    WORD = 4,
};

/* ---- Objects ---- */

/* The parts of a file may be anywhere in a library, so nothing here needs them to be aligned. */
struct object object_read(const char *file, const uint8_t *at, uint32_t size)
{
    static uint32_t machine;
    struct object object = {.file = file};
    struct object_header *const header = &object.header;

    if (size >= sizeof *header) {
        memcpy(header, at, sizeof *header);
    }
    if (header->magic != OBJECT_MAGIC || header->version != OBJECT_VERSION) {
        stop("%s isn't an object file", file);
    }
    /* The first one says which processor the program is for. */
    machine = machine == 0 ? header->machine : machine;
    if (header->machine != machine) {
        stop("%s is for another processor than the files before it", file);
    }
    const uint64_t whole = sizeof *header + (uint64_t)header->code_size + header->data_size +
                           ((uint64_t)header->symbol_count * sizeof(struct symbol)) +
                           ((uint64_t)header->change_count * sizeof(struct change)) +
                           header->name_size;
    if (whole != size || header->name_size == 0 || at[size - 1] != 0) {
        stop("%s is damaged", file);
    }
    object.code = at + sizeof *header;
    object.data = object.code + header->code_size;
    object.symbols = object.data + header->data_size;
    object.changes = object.symbols + (header->symbol_count * sizeof(struct symbol));
    object.names = (const char *)object.changes + (header->change_count * sizeof(struct change));
    return object;
}

struct symbol object_get_symbol(const struct object *object, uint32_t number)
{
    struct symbol symbol;

    memcpy(&symbol, object->symbols + (number * sizeof symbol), sizeof symbol);
    if (symbol.name >= object->header.name_size || symbol.section >= SECTION_COUNT) {
        stop("%s is damaged", object->file);
    }
    return symbol;
}

struct change object_get_change(const struct object *object, uint32_t number)
{
    struct change change;

    memcpy(&change, object->changes + (number * sizeof change), sizeof change);
    const uint32_t size =
        change.section == SECTION_CODE ? object->header.code_size : object->header.data_size;
    if (change.symbol >= object->header.symbol_count || change.kind > CHANGE_WORD_A64 ||
        (change.section != SECTION_CODE && change.section != SECTION_DATA) || size < WORD ||
        change.offset > size - WORD) {
        stop("%s is damaged", object->file);
    }
    return change;
}

/* ---- Libraries ---- */

bool is_library(const struct bytes *file)
{
    return file->used >= LIBRARY_HEADER && word_get(file->at) == LIBRARY_MAGIC;
}

static void add_word(struct bytes *to, uint32_t word)
{
    uint8_t bytes[WORD];

    word_put(bytes, word);
    bytes_add(to, bytes, WORD);
}

struct bytes library_make(char **files, uint32_t count)
{
    struct bytes library = {0};
    struct bytes objects = {0};

    add_word(&library, LIBRARY_MAGIC);
    add_word(&library, count);
    for (uint32_t i = 0; i < count; i++) {
        const struct bytes object = file_read(files[i]);

        (void)object_read(files[i], object.at, object.used);
        add_word(&library, object.used);
        bytes_add(&objects, object.at, object.used);
        free(object.at);
    }
    bytes_add(&library, objects.at, objects.used);
    free(objects.at);
    return library;
}

/* Does this object have something that the program needs? */
static bool is_wanted(const struct object *object)
{
    for (uint32_t i = 0; i < object->header.symbol_count; i++) {
        const struct symbol symbol = object_get_symbol(object, i);

        if (symbol.name != 0 && symbol.section != SECTION_NONE &&
            join_wants(object->names + symbol.name)) {
            return true;
        }
    }
    return false;
}

static struct object *read_all(const char *name, const struct bytes *file, uint32_t count)
{
    struct object *const objects = calloc((size_t)count + 1, sizeof *objects);
    uint32_t at = LIBRARY_HEADER + (count * WORD);

    if (!objects) {
        stop("there isn't enough memory");
    }
    for (uint32_t i = 0; i < count; i++) {
        const uint32_t size = word_get(file->at + LIBRARY_HEADER + (i * WORD));

        if (size > file->used - at) {
            stop("%s is damaged", name);
        }
        objects[i] = object_read(name, file->at + at, size);
        at += size;
    }
    return objects;
}

void library_take(const char *name, const struct bytes *file)
{
    const uint32_t count = word_get(file->at + WORD);
    bool found = true;

    if (count > (file->used - LIBRARY_HEADER) / WORD) {
        stop("%s is damaged", name);
    }
    struct object *const objects = read_all(name, file, count);
    /* One that is taken may need another that was passed already. */
    while (found) {
        found = false;
        for (uint32_t i = 0; i < count; i++) {
            if (objects[i].file && is_wanted(&objects[i])) {
                join_object(&objects[i]);
                objects[i].file = NULL;
                found = true;
            }
        }
    }
    free(objects);
}
