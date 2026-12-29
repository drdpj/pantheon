/* What the parts of the linker share. toolchain.h says what is in each. */
#ifndef LINKER_H
#define LINKER_H

#include "toolchain.h"

/* An object file in memory, and where its parts are. */
struct object {
    const char *file; /* its name */
    struct object_header header;
    const uint8_t *code;
    const uint8_t *data;
    const uint8_t *symbols;
    const uint8_t *changes;
    const char *names;
};

/* ---- link_library.c ---- */

/* Checks that a file, or a part of one, is an object. */
struct object object_read(const char *file, const uint8_t *at, uint32_t size);
struct symbol object_get_symbol(const struct object *object, uint32_t number);
struct change object_get_change(const struct object *object, uint32_t number);

bool is_library(const struct bytes *file);
/* Makes a library of some object files. */
struct bytes library_make(char **files, uint32_t count);
/* Joins what is needed from a library, and what that needs, and so on. */
void library_take(const char *name, const struct bytes *file);

/* ---- link_join.c ---- */

void join_start(void);
void join_object(const struct object *object);
/* Has something used this name that nothing has yet? */
bool join_wants(const char *name);
/* The whole program. "is_shown" lists the names that Panos must have. */
struct bytes join_finish(bool is_shown);

#endif
