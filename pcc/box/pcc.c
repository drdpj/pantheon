/* The command "pcc", in a box: compiles C99 and links it, as pcc.py does on another computer.

     pcc hello.c                      makes hello-rif, so then "hello" runs it
     pcc hello.c +c                   stops at an object, hello-o
     pcc hello.c +S                   stops at the assembly language, hello-s
     pcc one.c two.o +o both.rif      several files, and another name

   +DNAME, +DNAME=VALUE and +IDIRECTORY are as the options with a '-' of any C compiler. Those with
   a
   '-' work too, if Panos lets them through. It looks for options of its own in all that is typed,
   even inside a word: the "-c" of "hello-c" chooses a stream. So files are named with a dot here,
   and "hello.c" is Panos's "hello-c". Just "hello" is that too.

   Each stage is a program of its own in the directory "pcc:", which box/system.c looks for. Panos
   runs them, one after another, in this box. */
#include <stdio.h>
#include <stdlib.h>
#include <string.h>

enum {
    MOST_FILES = 60,
    NAME_SIZE = 200,
    LINE_SIZE = 4000,
};

/* How this is always told that it is on Pantheon. The library's main sets up its files, and then
   calls the program's. */
#ifdef __arm__
#define PROCESSOR "__arm__=1"
#define ASSEMBLER "pcc:asarm"
#elif defined __aarch64__
#define PROCESSOR "__aarch64__=1"
#define ASSEMBLER "pcc:asa64"
#else
#define PROCESSOR "__i386__=1"
#define ASSEMBLER "pcc:as86"
#endif
static const char predefined[] = "+D__PCC__=1," PROCESSOR ",__panos__=1,__pantheon__=1,"
                                 "__STDC_VERSION__=199901L,_ACORN=,main=ansi_main";
static const char compiler[] = "+xuchar +xtemps +xdeljumps +xinline";

static char files[MOST_FILES][NAME_SIZE];
static int file_count;
static char given[LINE_SIZE];  /* the -D and -I, for the first stage */
static char output[NAME_SIZE]; /* or empty */
static char last_stage;        /* 'c', 'S', or 0 for a whole program */
static char line[LINE_SIZE];

static void fail(const char *what, const char *name)
{
    (void)fprintf(stderr, "pcc: %s%s\n", what, name);
    exit(1);
}

/* Adds one text to another. "room" is all that there is for both. */
static void join(char *to, size_t room, const char *text)
{
    const size_t length = strlen(to);
    const size_t size = strlen(text) + 1;

    if (length + size > room) {
        fail("this is too long: ", text);
    }
    memcpy(to + length, text, size);
}

/* Copies a name to where there is room for NAME_SIZE. */
static void copy_name(char *to, const char *name)
{
    to[0] = 0;
    join(to, NAME_SIZE, name);
}

/* ---- Lines for Panos ---- */

static void begin(const char *text)
{
    line[0] = 0;
    join(line, sizeof line, text);
}

static void add(const char *text)
{
    join(line, sizeof line, " ");
    join(line, sizeof line, text);
}

/* Has Panos obey the line. If that fails, the program has said why, and what it made is no use. */
static int obey(const char *made)
{
    /* Running programs is what this is for. */
    if (system(line) == 0) { // NOLINT(cert-env33-c,bugprone-command-processor)
        return 1;
    }
    (void)remove(made);
    return 0;
}

/* ---- Names ---- */

/* Gives a file's name another extension. In Panos those come after a '-'. */
static void change_name(char *to, const char *name, const char *extension)
{
    const char *dash = strrchr(name, '-');
    const size_t length = dash ? (size_t)(dash - name) : strlen(name);

    copy_name(to, name);
    to[length] = 0;
    join(to, NAME_SIZE, extension);
}

static int has_extension(const char *name, const char *extension)
{
    const size_t length = strlen(name);
    const size_t size = strlen(extension);

    return length > size && strcmp(name + length - size, extension) == 0;
}

/* Changes a name that was typed to the one that Panos has for the file. One that has no extension
   is for a C file. */
static void take_name(char *to, const char *typed)
{
    static const char *const extensions[] = {".c", ".s", ".o", ".rif", ".lib"};
    char *part;
    size_t i;

    copy_name(to, typed);
    part = strrchr(to, '.');
    for (i = 0; part && i < sizeof extensions / sizeof *extensions; i++) {
        if (strcmp(part, extensions[i]) == 0) {
            *part = '-';
            return;
        }
    }
    if (!strchr(part ? part : to, '-')) {
        join(to, NAME_SIZE, "-c");
    }
}

static void must_exist(const char *name)
{
    FILE *const file = fopen(name, "rb");

    if (!file) {
        fail("there is no file ", name);
    }
    (void)fclose(file);
}

/* Adds a name to the line. The compiler changes "hello.i" to "hello-i" itself, and with the '-'
   Panos would take it for an option. */
static void add_name(const char *name)
{
    char dotted[NAME_SIZE];
    char *dash;

    copy_name(dotted, name);
    dash = strrchr(dotted, '-');
    if (dash) {
        *dash = '.';
    }
    add(dotted);
}

/* ---- The stages ---- */

/* Compiles a C file as far as assembly language. */
static void compile(const char *source, const char *assembly)
{
    char middle[NAME_SIZE];
    int is_good;

    change_name(middle, source, "-i");
    begin("pcc:cpp");
    add(predefined);
    if (given[0]) {
        add(given + 1); /* after the space */
    }
    add("+Spcc:include");
    add_name(source);
    add_name(middle);
    if (!obey(middle)) {
        exit(1);
    }
    begin("pcc:ccom");
    add(compiler);
    add_name(middle);
    add_name(assembly);
    is_good = obey(assembly);
    (void)remove(middle);
    if (!is_good) {
        exit(1);
    }
}

static void assemble(const char *assembly, const char *object)
{
    begin(ASSEMBLER);
    add(assembly);
    add("-o");
    add(object);
    if (!obey(object)) {
        exit(1);
    }
}

/* Makes one file into an object, or as far as is wanted. "object" gets its name. */
static void make_object(const char *source, char *object)
{
    char assembly[NAME_SIZE];
    const int is_c = has_extension(source, "-c");

    if (has_extension(source, "-o")) {
        copy_name(object, source);
        return;
    }
    if (!is_c && !has_extension(source, "-s")) {
        fail("this isn't C (.c), assembly language (.s) or an object (.o): ", source);
    }
    change_name(assembly, source, "-s");
    if (last_stage == 'S' && output[0]) {
        copy_name(assembly, output);
    }
    if (is_c) {
        compile(source, assembly);
    }
    if (last_stage == 'S') {
        return;
    }
    change_name(object, source, "-o");
    if (last_stage == 'c' && output[0]) {
        copy_name(object, output);
    }
    assemble(assembly, object);
    if (is_c) {
        (void)remove(assembly);
    }
}

/* Joins the objects with what they need of the library. Those that were made here go after that. */
static void link_all(char objects[][NAME_SIZE])
{
    char program[NAME_SIZE];
    int is_good;
    int i;

    change_name(program, files[0], "-rif");
    if (output[0]) {
        copy_name(program, output);
    }
    begin("pcc:link86 -o");
    add(program);
    for (i = 0; i < file_count; i++) {
        add(objects[i]);
    }
    add("pcc:pcc-lib");
    is_good = obey(program);
    for (i = 0; i < file_count; i++) {
        if (!has_extension(files[i], "-o")) {
            (void)remove(objects[i]);
        }
    }
    if (!is_good) {
        exit(1);
    }
}

/* ---- Arguments ---- */

static void take_option(int count, char **arguments, int *at)
{
    const char *option = arguments[*at] + 1;

    if (strcmp(option, "o") == 0 && *at + 1 < count) {
        (*at)++;
        take_name(output, arguments[*at]);
    } else if (strcmp(option, "c") == 0 || strcmp(option, "S") == 0) {
        last_stage = option[0];
    } else if (option[0] != 0 && strchr("DIU", option[0]) && option[1] != 0) {
        join(given, sizeof given, " +");
        join(given, sizeof given, option);
    } else {
        fail("what is this? ", arguments[*at]);
    }
}

int main(int count, char **arguments)
{
    static char objects[MOST_FILES][NAME_SIZE];
    int i;

    for (i = 1; i < count; i++) {
        if (arguments[i][0] == '-' || arguments[i][0] == '+') {
            take_option(count, arguments, &i);
        } else if (file_count == MOST_FILES) {
            fail("there are too many files", "");
        } else {
            take_name(files[file_count], arguments[i]);
            file_count++;
        }
    }
    if (file_count == 0) {
        fail("compiles C. For example: ", "pcc hello.c, and then: hello");
    }
    if (last_stage && output[0] && file_count > 1) {
        fail("one name isn't enough for all of these: ", output);
    }
    for (i = 0; i < file_count; i++) {
        must_exist(files[i]);
    }
    for (i = 0; i < file_count; i++) {
        make_object(files[i], objects[i]);
    }
    if (!last_stage) {
        link_all(objects);
    }
    return 0;
}
