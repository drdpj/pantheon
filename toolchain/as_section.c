/* What is assembled so far, and the lengths of its jumps.

   On x86 a jump has 2 bytes if it isn't far, and 5 or 6 if it is. That isn't known until everything
   between is there, which can have other jumps in it. So the jumps are kept apart from the bytes,
   and so is what aligns something. At first all jumps are short. Then those that can't be are made
   long, which can make others too far, until there are no more. If something is aligned between a
   jump and where it goes, it may turn out in the end that it could have been short. That does no
   harm. On ARM every jump has the same length, so what aligns something is all that is kept
   apart. */
#include "assembler.h"

enum {
    SHORT_JUMP = 2,
    JUMP = 0xEB,
    LONG_JUMP = 0xE9,
    LONG_BRANCH = 0x10, /* what to add to the code of a short one, after a 0x0F */
};

struct part_contents parts[PART_COUNT];
enum part current_part = PART_CODE;

/* ---- While the source is read ---- */

void put_byte(uint32_t byte)
{
    const uint8_t value = (uint8_t)byte;

    bytes_add(&parts[current_part].bytes, &value, 1);
}

void put_number(uint32_t number, uint32_t size)
{
    for (uint32_t i = 0; i < size; i++) {
        put_byte(number >> (8 * i));
    }
}

static void add_place(struct value to, enum place_kind kind)
{
    struct part_contents *const part = &parts[current_part];

    part->places =
        make_room(part->places, part->place_count, &part->place_room, sizeof *part->places);
    part->places[part->place_count] = (struct address_place){
        .kind = kind,
        .at = part->bytes.used,
        .pieces = part->piece_count,
        .to = to,
    };
    part->place_count++;
}

void put_value(struct value value)
{
    if (value.symbol != NO_SYMBOL) {
        add_place(value, PLACE_WORD);
    }
    put_number(value.extra, 4);
}

void put_distance(uint32_t word, struct value to)
{
    add_place(to, PLACE_DISTANCE);
    put_number(word, 4);
}

void put_split(uint32_t low, uint32_t high, struct value value)
{
    add_place(value, PLACE_SPLIT);
    put_number(low, 4);
    put_number(high, 4);
}

static void add_piece(struct piece piece)
{
    struct part_contents *const part = &parts[current_part];

    piece.at = part->bytes.used;
    part->pieces =
        make_room(part->pieces, part->piece_count, &part->piece_room, sizeof *part->pieces);
    part->pieces[part->piece_count] = piece;
    part->piece_count++;
}

void put_alignment(uint32_t alignment)
{
    if (alignment == 0 || (alignment & (alignment - 1)) != 0) {
        stop("it can't be aligned to %u", (unsigned)alignment);
    }
    if (current_part == PART_CODE) {
        target_before_gap();
    }
    if (parts[current_part].alignment < alignment) {
        parts[current_part].alignment = alignment;
    }
    add_piece((struct piece){.alignment = alignment});
}

void put_jump(uint32_t opcode, struct value to)
{
    add_piece((struct piece){.opcode = opcode, .to = to});
}

/* ---- At the end ---- */

/* Is it in this part? */
bool jump_is_inside(const struct value *to, enum part part)
{
    return to->symbol != NO_SYMBOL && labels[to->symbol].part == part;
}

uint32_t final_place(enum part part, uint32_t at, uint32_t pieces)
{
    return at + (parts[part].sizes ? parts[part].sizes[pieces] : 0);
}

static uint32_t long_size(const struct piece *jump)
{
    return jump->opcode == JUMP ? 5 : 6;
}

/* Adds up the pieces, with the jumps as they are now. */
static void add_up(struct part_contents *part)
{
    uint32_t total = 0;

    for (uint32_t i = 0; i < part->piece_count; i++) {
        const struct piece *const piece = &part->pieces[i];

        part->sizes[i] = total;
        if (piece->alignment != 0) {
            total += (0 - (piece->at + total)) % piece->alignment;
        } else {
            total += piece->is_long ? long_size(piece) : SHORT_JUMP;
        }
    }
    part->sizes[part->piece_count] = total;
}

/* How far a jump goes, from the end of it. */
static uint32_t distance(enum part part, uint32_t number)
{
    const struct piece *const jump = &parts[part].pieces[number];
    const struct label *const label = &labels[jump->to.symbol];

    return final_place(part, label->at, label->pieces) + jump->to.extra -
           final_place(part, jump->at, number + 1);
}

static bool make_longer(enum part part)
{
    bool found = false;

    for (uint32_t i = 0; i < parts[part].piece_count; i++) {
        struct piece *const piece = &parts[part].pieces[i];

        if (piece->alignment != 0 || piece->is_long) {
            continue;
        }
        /* -128 to 127 fit in a byte. */
        if (!jump_is_inside(&piece->to, part) || distance(part, i) + 128 > 255) {
            piece->is_long = true;
            found = true;
        }
    }
    return found;
}

static void write_jump(struct bytes *bytes, enum part part, uint32_t number)
{
    const struct piece *const jump = &parts[part].pieces[number];
    const bool is_inside = jump_is_inside(&jump->to, part);
    const uint32_t to = is_inside ? distance(part, number) : 0;
    uint8_t code[6] = {(uint8_t)jump->opcode, (uint8_t)to};
    uint32_t size = 1;

    if (!jump->is_long) {
        bytes_add(bytes, code, SHORT_JUMP);
        return;
    }
    if (jump->opcode == JUMP) {
        code[0] = LONG_JUMP;
    } else {
        code[0] = 0x0F;
        code[1] = (uint8_t)(jump->opcode + LONG_BRANCH);
        size = 2;
    }
    word_put(code + size, to);
    bytes_add(bytes, code, size + 4);
}

/* Puts the pieces between the bytes. */
static struct bytes join(enum part number)
{
    const struct part_contents *const part = &parts[number];
    struct bytes all = {0};
    uint32_t done = 0;

    for (uint32_t i = 0; i < part->piece_count; i++) {
        const struct piece *const piece = &part->pieces[i];
        const uint32_t size = part->sizes[i + 1] - part->sizes[i];

        bytes_add(&all, part->bytes.at + done, piece->at - done);
        done = piece->at;
        if (piece->alignment == 0) {
            write_jump(&all, number, i);
        } else if (number == PART_CODE) {
            target_fill_gap(&all, size);
        } else {
            bytes_add_zeros(&all, size);
        }
    }
    bytes_add(&all, part->bytes.at + done, part->bytes.used - done);
    return all;
}

void sections_finish(void)
{
    for (enum part i = PART_CODE; i <= PART_CONSTANTS; i++) {
        struct part_contents *const part = &parts[i];
        uint32_t room = 0;

        while (room <= part->piece_count) {
            part->sizes = make_room(part->sizes, room, &room, sizeof *part->sizes);
        }
        do {
            add_up(part);
        } while (make_longer(i));
        part->bytes = join(i);
    }
}
