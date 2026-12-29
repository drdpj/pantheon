/* What has a name in a source. */
#include "assembler.h"

#include <string.h>

enum {
    HASH_SIZE = 4096,
    DIGITS = 10,
};

struct label *labels;
uint32_t label_count;
static uint32_t label_room;
static int32_t first[HASH_SIZE]; /* the number of a label, and 1 more */
static int32_t before[DIGITS];   /* the last "1:" and so on, and 1 more */
static int32_t after[DIGITS];    /* the next one, if something has used it */

static int32_t add(const char *name, uint32_t length)
{
    struct bytes copy = {0};

    labels = make_room(labels, label_count, &label_room, sizeof *labels);
    if (name) {
        bytes_add(&copy, name, length);
        bytes_add_zeros(&copy, 1);
    }
    labels[label_count].name = (char *)copy.at;
    return (int32_t)label_count++;
}

int32_t label_find(const char *name, uint32_t length)
{
    uint32_t hash = 0;

    for (uint32_t i = 0; i < length; i++) {
        hash = (hash * 31) + (uint8_t)name[i];
    }
    hash %= HASH_SIZE;
    for (int32_t i = first[hash] - 1; i >= 0; i = labels[i].next - 1) {
        if (strncmp(labels[i].name, name, length) == 0 && labels[i].name[length] == 0) {
            return i;
        }
    }
    const int32_t number = add(name, length);
    labels[number].next = first[hash];
    first[hash] = number + 1;
    return number;
}

int32_t label_numbered(uint32_t digit, bool is_after)
{
    int32_t *const found = is_after ? &after[digit] : &before[digit];

    if (*found == 0 && !is_after) {
        stop("there is no %u: before this", (unsigned)digit);
    }
    if (*found == 0) {
        *found = add(NULL, 0) + 1;
    }
    return *found - 1;
}

/* Says that a label is here. */
void label_define(int32_t number)
{
    struct label *const label = &labels[number];

    if (label->part != PART_NONE) {
        stop("%s is here twice", label->name);
    }
    label->part = current_part;
    label->at = parts[current_part].bytes.used;
    label->pieces = parts[current_part].piece_count;
    if (current_part == PART_CODE) {
        target_note_label(number);
    }
}

void label_define_numbered(uint32_t digit)
{
    const int32_t number = label_numbered(digit, true);

    label_define(number);
    before[digit] = number + 1;
    after[digit] = 0;
}
