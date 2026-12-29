/* Starts Panos in a box. This takes the place of decompile/system/system.c, which starts it on a
   machine of its own. It leaves out the tests and the small prompt, and adds "pipe:". */
#include "box.h"
#include "discs.h"
#include "files.h"
#include "machine.h"
#include "../../decompile/io/io_keyboard.h"
#include "../../decompile/io/io_processor.h"
#include "../../decompile/io/io_screen.h"
#include "../../decompile/panos/command.h"
#include "../../decompile/panos/file.h"
#include "../../decompile/panos/port_devices.h"
#include "../../decompile/panos/program_private.h"
#include "../../decompile/panos/random.h"
#include "../../decompile/panos/store_device.h"
#include "../../decompile/programs/running.h"
#include "../../decompile/system/programs.h"
#include "../shared/ask.h"

enum {
    KILOBYTE = 1024,
    MEGABYTE = 1024 * KILOBYTE,
    MODULES_START = 4 * KILOBYTE,
    MODULES_END = 64 * KILOBYTE,
    HEAP_START = MEGABYTE,
    STACK_TOP = (16 * MEGABYTE) - 256,
    GLOBAL_STRINGS_SIZE = 4 * KILOBYTE,
};

_Noreturn void box_main(void); /* NOLINT(misc-use-internal-linkage) */

static void put(const char *s)
{
    for (; *s; s++) {
        Console_Put((uint8_t)*s);
    }
}

static void put_greeting(void)
{
    const uint32_t number = shared_page()->number;
    const char digits[] = {(char)('0' + (number / 10 % 10)), (char)('0' + (number % 10)), 0};

    put("Panos 1.40 in C, on Pantheon: box ");
    put(number >= 10 ? digits : digits + 1);
    put("\n");
    put("Type help for Acorn's programs, and pc:help for Pantheon's and the keys\n\n");
}

/* Gives Panos its 16 MB, in the same places as the port does. */
static void start_store(void)
{
    running_set_stack(STACK_TOP);
    Store_Initialise(MODULES_START, MODULES_END, HEAP_START, STACK_TOP);
}

static void set_string(const char *name, const char *value)
{
    (void)GlobalString_SetGlobalString(name, String_LengthS(name), value, String_LengthS(value));
}

/* Types the command that the box was started with, a character each time that Panos waits for one.
 */
static void type_command(void)
{
    static const char *next;

    next = next ? next : shared_page()->command;
    if (*next == 0) {
        io_waiting = programs_serve_events;
    } else if (io_count_keys() == 0) {
        const char c = *next;

        next++;
        io_type(c == '\n' ? '\r' : (uint8_t)c, true);
    }
    programs_serve_events();
}

/* A card for a Pi can have pcc for both of its kernels, so they have different names there. */
#ifdef __aarch64__
#define PCC "pcc64"
#else
#define PCC "pcc"
#endif

/* Adds a place to those where Panos looks for programs. */
static void add_to_path(const char *place)
{
    static const char name[] = "CLI$Path";
    char path[160];
    uint32_t length;

    if (GlobalString_GetGlobalString(path, sizeof path - 1, &length, name, sizeof name - 1) >= 0) {
        path[length] = 0;
        String_ConcatCC(path, length, place, String_LengthS(place), path, sizeof path);
        set_string(name, path);
        (void)Program_SetKnownCommandsPath(path, String_LengthS(path));
    }
}

/* Looks for pcc, which is in the directory above on one of the discs. Its programs are "pcc:" after
   this, and are found by their names. An alias wouldn't do, as Panos reads the arguments of those
   itself. */
static void find_pcc(void)
{
    static const char *const devices[] = {"pfs", "host", "adfs"};

    enum {
        DRIVES = 4,
        COUNT = DRIVES * sizeof devices / sizeof *devices,
        ROOM = 40,
    };

    for (uint32_t i = 0; i < COUNT; i++) {
        const char *device = devices[i / DRIVES];
        char rest[] = "::0.$." PCC ".";
        struct file_information information;
        struct time_stamp date;
        char directory[ROOM];
        char file[ROOM];

        rest[2] = (char)('0' + (i % DRIVES));
        String_ConcatCC(device, String_LengthS(device), rest, sizeof rest, directory, ROOM);
        String_ConcatCC(directory, ROOM, "pcc-rif", sizeof "pcc-rif", file, ROOM);
        if (File_GetFileInformation(&information, &date, file, String_LengthS(file)) >= 0) {
            set_string("Context$pcc", directory);
            add_to_path(", pcc:");
            return;
        }
    }
}

/* Has cc, pascal and link make programs for the processor that this runs on, as "pc:native" does.
   "pc:native off" is for 32016 programs. Acorn's "!Panos" chooses its own back end, so this comes
   after that. */
void choose_native(void)
{
    set_string("LL$be", "pc:backend-rif");
    set_string("Alias$link", "pc:nlink");
    find_pcc();
}

/* Panos waits for a key for the first time, so "!Panos" has been obeyed. */
static void begin_typing(void)
{
    io_waiting = type_command;
    choose_native();
    programs_serve_events();
}

/* Runs Panos's own prompt, again and again. If there is no "!Panos" to say where programs are, they
   are in the working directory and in the image. */
_Noreturn static void run_prompt(void)
{
    static const char name[] = "CLI$Path";
    static const char path[] = "@,pc:";

    set_string(name, path);
    (void)Program_SetKnownCommandsPath(path, sizeof path - 1);
    if (shared_page()->program == PROGRAM_RUN) {
        run_program();
        (void)Command_InterpretCommands();
    } else {
        io_waiting = begin_typing;
    }
    for (;;) {
        Command_Initialise();
        (void)Command_Main();
    }
}

/* start.S calls this. The order matters: each needs some of those before it. */
void box_main(void)
{
    io_start();
    io_vdu_start();
    keyboard_start();
    hardware_allow_interrupts();
    Error_Initialise();
    start_store();
    IO_Initialise();
    Error_LoadTexts();
    GlobalString_Initialise(GLOBAL_STRINGS_SIZE);
    programs_start();
    Random_Initialise();
    Program_Initialise();
    /* An error is reported with the modules of the program, so there must be room for some. */
    (void)Loader_PushEnvironment();
    pc_device_start();
    (void)StoreDevice_Start();
    Ports_Start();
    pipe_device_start();
    clock_start();
    discs_start();
    box_commands_start();
    if (shared_page()->program == PROGRAM_FILES) {
        files_run();
    }
    if (shared_page()->program == PROGRAM_PANOS) {
        Device_ResetConsole();
        put_greeting();
    }
    run_prompt();
}
