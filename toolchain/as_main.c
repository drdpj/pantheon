/* An assembler for what pcc writes for x86, and no more. With arm_*.c in place of x86_*.c, and
   v6_*.c or a64_*.c, it makes ARM code that does the same.

   usage: as86 SOURCE [-o OBJECT]      or asarm, or asa64

   If that isn't given, the object is SOURCE with .o for its ending, or -o in Panos. */
#include "assembler.h"

#include <ctype.h>
#include <stdio.h>
#include <string.h>

/* Takes out what is after a "#", and what is between the marks of a comment as in C. */
static void remove_comments(char *line)
{
    static bool is_inside; /* of one that goes on for several lines */
    bool is_text = false;

    for (char *at = line; *at != 0; at++) {
        if (is_inside) {
            is_inside = at[0] != '*' || at[1] != '/';
            if (!is_inside) {
                *at++ = ' ';
            }
            *at = ' ';
        } else if (*at == '\\' && at[1] != 0) {
            at++;
        } else if (*at == '"') {
            is_text = !is_text;
        } else if (!is_text && at[0] == '/' && at[1] == '*') {
            is_inside = true;
            *at++ = ' ';
            *at = ' ';
        } else if (!is_text && *at == '#') {
            *at = 0;
            return;
        }
    }
}

/* Labels at the start of a line, such as "main:" and "1:". */
static void read_labels(void)
{
    for (;;) {
        skip_spaces();
        const uint32_t length = name_length(next);

        if (length == 0 || next[length] != ':') {
            return;
        }
        if (isdigit((unsigned char)*next)) {
            label_define_numbered((uint32_t)(*next - '0'));
        } else {
            label_define(label_find(next, length));
        }
        next += length + 1;
    }
}

static void assemble_line(char *line)
{
    remove_comments(line);
    next = line;
    read_labels();
    if (*next == 0) {
        return;
    }
    bool has_more = false;
    do {
        const char *const name = next;
        const uint32_t length = name_length(next);

        if (length == 0) {
            stop("this isn't an instruction: %s", next);
        }
        next += length;
        if (*name == '.') {
            assemble_directive(name, length);
        } else {
            has_more = assemble_instruction(name, length);
        }
    } while (has_more);
    skip_spaces();
    if (*next != 0) {
        stop("there is something after the end: %s", next);
    }
}

static void assemble(const char *name)
{
    char *line = (char *)file_read(name).at;

    target_start(line);
    for (uint32_t number = 1; line; number++) {
        char *const end = strchr(line, '\n');

        if (end) {
            *end = 0;
        }
        (void)snprintf(message_start, MESSAGE_START_SIZE, "%s: %.250s, line %u", target_name, name,
                       (unsigned)number);
        assemble_line(line);
        line = end ? end + 1 : NULL;
    }
    (void)snprintf(message_start, MESSAGE_START_SIZE, "%s: %.250s", target_name, name);
    target_finish();
}

/* SOURCE with another ending. In Panos a "-" comes before that, and elsewhere a ".". */
static const char *object_name(const char *source)
{
    static char name[FILENAME_MAX];
    size_t length = strlen(source);

    (void)snprintf(name, sizeof name - 2, "%s", source);
    if (length > 2 && (source[length - 2] == '-' || source[length - 2] == '.')) {
        length -= 2;
    }
    name[length + 1] = 'o';
    name[length + 2] = 0;
    if (source[length] == 0) {
        name[length] = '.';
    }
    return name;
}

int main(int argc, char **argv)
{
    const char *source = NULL;
    const char *object = NULL;

    (void)snprintf(message_start, MESSAGE_START_SIZE, "%s", target_name);
    for (int i = 1; i < argc; i++) {
        if (strcmp(argv[i], "-o") == 0 && i + 1 < argc) {
            object = argv[++i];
        } else if (argv[i][0] == '-' || source) {
            stop("it doesn't know what to do with %s", argv[i]);
        } else {
            source = argv[i];
        }
    }
    if (!source) {
        stop("usage: %s SOURCE [-o OBJECT]", target_name);
    }
    if (!object) {
        object = object_name(source);
    }
    assemble(source);
    const struct bytes file = write_object();
    file_write(object, &file);
    return 0;
}
