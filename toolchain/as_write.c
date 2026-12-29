/* Turns what is assembled into an object file. */
#include "assembler.h"

static struct output output;
static uint32_t starts[PART_COUNT];          /* where each part is in its section */
static uint32_t *numbers;                    /* of each label in the object, and 1 more */
static uint32_t section_symbols[PART_COUNT]; /* the start of each part's section, and 1 more */

static const uint32_t sections[] = {
    [PART_NONE] = SECTION_NONE,      [PART_CODE] = SECTION_CODE, [PART_DATA] = SECTION_DATA,
    [PART_CONSTANTS] = SECTION_DATA, [PART_ZERO] = SECTION_ZERO, [PART_SHARED] = SECTION_SHARED,
};

/* Where a label is in its section. */
static uint32_t place_of(const struct label *label)
{
    if (label->part == PART_NONE || label->part == PART_SHARED) {
        return label->at;
    }
    return starts[label->part] + final_place(label->part, label->at, label->pieces);
}

static void add_symbols(void)
{
    uint32_t room = 0;

    while (room <= label_count) {
        numbers = make_room(numbers, room, &room, sizeof *numbers);
    }
    for (uint32_t i = 0; i < label_count; i++) {
        struct label *const label = &labels[i];

        if (label->part == PART_NONE) {
            if (label->is_used && !label->name) {
                stop("a numbered label isn't there");
            }
            label->is_global = label->is_used;
        }
        if (label->is_global) {
            numbers[i] =
                output_add_symbol(&output, label->name, sections[label->part], place_of(label)) + 1;
        }
    }
}

/* A symbol for the start of a section. The others that have no name are some way from it. */
static uint32_t section_symbol(enum part part)
{
    if (section_symbols[part] == 0) {
        section_symbols[part] = output_add_symbol(&output, NULL, sections[part], 0) + 1;
    }
    return section_symbols[part] - 1;
}

/* A word that has an address. What is there is added to where the symbol is. */
static void add_address(struct change change, const struct address_place *place, uint8_t *word)
{
    const struct label *const label = &labels[place->to.symbol];

    if (label->is_global) {
        change.symbol = numbers[place->to.symbol] - 1;
    } else {
        change.symbol = section_symbol(label->part);
        if (place->kind == PLACE_SPLIT) {
            target_put_split(word, place->to.extra + place_of(label));
        } else {
            word_put(word, place->to.extra + place_of(label));
        }
    }
    change.kind = place->kind == PLACE_SPLIT ? CHANGE_WORD_A64 : CHANGE_WORD;
    output_add_change(&output, change);
}

/* A word that has the distance to something, in code. */
static void add_distance(struct change change, struct value to, uint8_t *word)
{
    if (to.symbol == NO_SYMBOL) {
        stop("it can't go to a number");
    }
    const struct label *const label = &labels[to.symbol];
    if (label->part == PART_CODE) {
        word_put(word, target_distance(word_get(word), change.offset, place_of(label) + to.extra));
        return;
    }
    if (label->is_global && to.extra == 0) {
        change.symbol = numbers[to.symbol] - 1;
    } else if (label->part == PART_NONE || label->part == PART_SHARED) {
        stop("it can't go to a place inside %s, which is in another file", label->name);
    } else {
        change.symbol =
            output_add_symbol(&output, NULL, sections[label->part], place_of(label) + to.extra);
    }
    change.kind = target_call;
    output_add_change(&output, change);
}

static void add_changes(enum part number, struct bytes *section)
{
    const struct part_contents *const part = &parts[number];

    for (uint32_t i = 0; i < part->place_count; i++) {
        const struct address_place *const place = &part->places[i];
        const struct change change = {
            .section = sections[number],
            .offset = starts[number] + final_place(number, place->at, place->pieces),
        };

        if (place->kind == PLACE_DISTANCE) {
            add_distance(change, place->to, section->at + change.offset);
        } else {
            add_address(change, place, section->at + change.offset);
        }
    }
    /* The jumps to other files. */
    for (uint32_t i = 0; i < part->piece_count; i++) {
        const struct piece *const piece = &part->pieces[i];

        if (piece->alignment == 0 && !jump_is_inside(&piece->to, number)) {
            const uint32_t end = starts[number] + final_place(number, piece->at, i + 1);

            add_distance((struct change){.section = sections[number], .offset = end - 4}, piece->to,
                         section->at + end - 4);
        }
    }
}

struct bytes write_object(void)
{
    sections_finish();
    output_start(&output, target_machine);
    output.code = parts[PART_CODE].bytes;
    output.data = parts[PART_DATA].bytes;
    output.zeros = parts[PART_ZERO].bytes.used;
    if (parts[PART_CONSTANTS].bytes.used != 0) {
        const uint32_t alignment = parts[PART_CONSTANTS].alignment;

        bytes_align(&output.data, alignment != 0 ? alignment : 1);
        starts[PART_CONSTANTS] = output.data.used;
        bytes_add(&output.data, parts[PART_CONSTANTS].bytes.at, parts[PART_CONSTANTS].bytes.used);
    }
    add_symbols();
    add_changes(PART_CODE, &output.code);
    add_changes(PART_DATA, &output.data);
    add_changes(PART_CONSTANTS, &output.data);
    return output_file(&output);
}
