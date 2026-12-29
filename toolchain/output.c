/* An object file that is being made. */
#include "toolchain.h"

#include <string.h>

enum {
    ALIGNMENT = 8,
};

void output_start(struct output *output, uint32_t machine)
{
    memset(output, 0, sizeof *output);
    output->machine = machine;
    bytes_add_zeros(&output->names, 1); /* so no name is at 0 */
}

uint32_t output_add_symbol(struct output *output, const char *name, uint32_t section,
                           uint32_t value)
{
    const struct symbol symbol = {
        .name = name ? output->names.used : 0,
        .section = section,
        .value = value,
    };

    if (name) {
        bytes_add(&output->names, name, (uint32_t)strlen(name) + 1);
    }
    output->symbols = make_room(output->symbols, output->symbol_count, &output->symbol_room,
                                sizeof *output->symbols);
    output->symbols[output->symbol_count] = symbol;
    return output->symbol_count++;
}

void output_add_change(struct output *output, struct change change)
{
    output->changes = make_room(output->changes, output->change_count, &output->change_room,
                                sizeof *output->changes);
    output->changes[output->change_count] = change;
    output->change_count++;
}

/* Returns where there are some zeros. */
uint32_t output_reserve(struct output *output, uint32_t size, uint32_t alignment)
{
    const uint32_t start = output->zeros + ((0 - output->zeros) % alignment);

    output->zeros = start + size;
    return start;
}

struct bytes output_file(struct output *output)
{
    struct bytes file = {0};

    bytes_align(&output->code, ALIGNMENT);
    bytes_align(&output->data, ALIGNMENT);
    output_reserve(output, 0, ALIGNMENT);
    const struct object_header header = {
        .magic = OBJECT_MAGIC,
        .version = OBJECT_VERSION,
        .machine = output->machine,
        .code_size = output->code.used,
        .data_size = output->data.used,
        .zero_size = output->zeros,
        .symbol_count = output->symbol_count,
        .change_count = output->change_count,
        .name_size = output->names.used,
    };
    bytes_add(&file, &header, sizeof header);
    bytes_add(&file, output->code.at, output->code.used);
    bytes_add(&file, output->data.at, output->data.used);
    bytes_add(&file, output->symbols, output->symbol_count * (uint32_t)sizeof *output->symbols);
    bytes_add(&file, output->changes, output->change_count * (uint32_t)sizeof *output->changes);
    bytes_add(&file, output->names.at, output->names.used);
    return file;
}
