/* A linker for native programs on x86.

   usage: link86 -o PROGRAM [-names] FILE ...
          link86 -library -o LIBRARY OBJECT ...

   Each file is an object from as86, or a library. What is needed from a library is taken when its
   turn comes, so libraries are last. The names that nothing has must be Panos's: its loader looks
   for them when the program starts, and -names lists them. */
#include "linker.h"

#include <stdio.h>
#include <string.h>

struct request {
    const char *output;
    bool is_library;
    bool is_shown;
    char **files;
    uint32_t count;
};

/* Reads the command. The names of the files are moved to the front of "arguments". */
static struct request read_request(int count, char **arguments)
{
    struct request request = {.files = arguments};

    for (int i = 1; i < count; i++) {
        if (strcmp(arguments[i], "-o") == 0 && i + 1 < count) {
            request.output = arguments[++i];
        } else if (strcmp(arguments[i], "-library") == 0) {
            request.is_library = true;
        } else if (strcmp(arguments[i], "-names") == 0) {
            request.is_shown = true;
        } else if (arguments[i][0] == '-') {
            stop("it doesn't know what to do with %s", arguments[i]);
        } else {
            arguments[request.count++] = arguments[i];
        }
    }
    if (request.count == 0 || !request.output) {
        stop("usage: link86 -o PROGRAM [-names] FILE ...\n"
             "       link86 -library -o LIBRARY OBJECT ...");
    }
    return request;
}

static struct bytes make_program(const struct request *request)
{
    join_start();
    for (uint32_t i = 0; i < request->count; i++) {
        const char *const name = request->files[i];
        const struct bytes file = file_read(name);

        if (is_library(&file)) {
            library_take(name, &file);
        } else {
            const struct object object = object_read(name, file.at, file.used);
            join_object(&object);
        }
    }
    return join_finish(request->is_shown);
}

int main(int argc, char **argv)
{
    (void)snprintf(message_start, MESSAGE_START_SIZE, "link86");
    const struct request request = read_request(argc, argv);
    const struct bytes result =
        request.is_library ? library_make(request.files, request.count) : make_program(&request);

    file_write(request.output, &result);
    return 0;
}
