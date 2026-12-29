/* Memory that grows, files, and messages. */
#include "toolchain.h"

#include <stdarg.h>
#include <stdio.h>
#include <stdlib.h>
#include <string.h>

enum {
    FIRST_ROOM = 64,
    FIRST_FILE = 32768,
};

char message_start[MESSAGE_START_SIZE];

void stop(const char *format, ...)
{
    va_list arguments;

    (void)fprintf(stderr, "%s: ", message_start);
    va_start(arguments, format);
    (void)vfprintf(stderr, format, arguments);
    va_end(arguments);
    (void)fprintf(stderr, "\n");
    exit(EXIT_FAILURE);
}

void *make_room(void *array, uint32_t used, uint32_t *room, size_t unit)
{
    const uint32_t larger = *room != 0 ? *room * 2 : FIRST_ROOM;

    if (used < *room) {
        return array;
    }
    uint8_t *const all = realloc(array, larger * unit);
    if (!all) {
        stop("there isn't enough memory");
    }
    memset(all + (used * unit), 0, (larger - used) * unit);
    *room = larger;
    return all;
}

/* ---- Bytes ---- */

static void want(struct bytes *to, uint32_t count)
{
    while (to->room - to->used < count) {
        to->at = make_room(to->at, to->room, &to->room, 1);
    }
}

void bytes_add(struct bytes *to, const void *from, uint32_t count)
{
    if (count != 0) {
        want(to, count);
        memcpy(to->at + to->used, from, count);
        to->used += count;
    }
}

void bytes_add_zeros(struct bytes *to, uint32_t count)
{
    if (count != 0) {
        want(to, count);
        memset(to->at + to->used, 0, count);
        to->used += count;
    }
}

void bytes_align(struct bytes *to, uint32_t alignment)
{
    bytes_add_zeros(to, (0 - to->used) % alignment);
}

uint32_t word_get(const uint8_t *from)
{
    return from[0] | ((uint32_t)from[1] << 8) | ((uint32_t)from[2] << 16) |
           ((uint32_t)from[3] << 24);
}

void word_put(uint8_t *to, uint32_t word)
{
    to[0] = (uint8_t)word;
    to[1] = (uint8_t)(word >> 8);
    to[2] = (uint8_t)(word >> 16);
    to[3] = (uint8_t)(word >> 24);
}

/* ---- Files ---- */

struct bytes file_read(const char *name)
{
    struct bytes contents = {0};
    size_t count = 0;
    FILE *const file = fopen(name, "rb");

    if (!file) {
        stop("can't read %s", name);
    }
    do {
        want(&contents, FIRST_FILE);
        count = fread(contents.at + contents.used, 1, FIRST_FILE - 1, file);
        contents.used += (uint32_t)count;
    } while (count == FIRST_FILE - 1);
    if (ferror(file)) {
        stop("can't read all of %s", name);
    }
    (void)fclose(file);
    bytes_add_zeros(&contents, 1);
    contents.used--;
    return contents;
}

void file_write(const char *name, const struct bytes *contents)
{
    FILE *const file = fopen(name, "wb");

    if (!file) {
        stop("can't write %s", name);
    }
    const bool is_whole = fwrite(contents->at, 1, contents->used, file) == contents->used;
    if (fclose(file) != 0 || !is_whole) {
        (void)remove(name);
        stop("can't write all of %s", name);
    }
}
