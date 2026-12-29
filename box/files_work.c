/* What the file browser does with files. */
#include "files.h"
#include "../../decompile/panos/file.h"
#include "../../decompile/panos/machine.h"
#include "../shared/ask.h"

static uint32_t count_of(const char *text)
{
    return String_LengthS(text) + 1;
}

void files_say(const char *message)
{
    String_CopyCC(message, count_of(message), files.message, sizeof files.message - 1);
}

/* Says what Panos says about an error. */
static void say_error(result_t error)
{
    char facility[20];
    char interface[20];
    uint32_t length;

    Error_XGetErrorMessage(facility, sizeof facility, interface, sizeof interface, &length,
                           files.message, sizeof files.message - 1, &length, error);
    files.message[sizeof files.message - 1] = 0;
}

static const struct files_item *chosen_item(void)
{
    return files.chosen < files.count ? &files.items[files.chosen] : 0;
}

/* ---- Opening ---- */

/* Adds a text to the command for a new box. */
static void add(char *command, const char *text)
{
    String_ConcatCC(command, COMMAND_SIZE, text, count_of(text), command, COMMAND_SIZE);
}

/* Starts a program in a new box, in this directory. */
static void start_program(const char *before, const char *file)
{
    char command[COMMAND_SIZE] = "";

    add(command, files.path);
    add(command, "\n");
    add(command, before);
    add(command, file);
    add(command, "\n");
    if (ask(CALL_BOX_START, PROGRAM_RUN, address_of(command), String_LengthS(command), 0) < 0) {
        files_say("There is no memory for another. Close something first");
    }
}

void files_open(void)
{
    const struct files_item *item = chosen_item();
    char path[FILES_PATH];
    uint32_t dash = 0;

    if (!item) {
        return;
    }
    if (item->kind == FILES_DISC) {
        files_go(item->name);
        return;
    }
    if (!files_join(path, item->name)) {
        files_say("The path is too long");
        return;
    }
    switch (item->kind) {
    case FILES_DIRECTORY:
        files_go(path);
        break;
    case FILES_PROGRAM: /* Panos finds it by its name without the extension */
        if (String_FindS(path, '-', &dash)) {
            path[dash] = 0;
        }
        start_program("", path);
        break;
    case FILES_TEXT:
        start_program("!edit ", path);
        break;
    default:
        files_say("There is no program for this kind of file");
        break;
    }
}

/* ---- Copying ---- */

/* Copies through memory, so the file must fit in Panos's 16 MB. The date and attributes go too. */
static result_t copy(const char *from, const char *to)
{
    struct file_information information;
    struct time_stamp date;
    address_t memory;
    result_t result = File_GetFileInformation(&information, &date, from, count_of(from));

    if (result < 0) {
        return result;
    }
    result = Store_SystemAllocate(&memory, (int32_t)information.length + 1);
    if (result < 0) {
        return result;
    }
    result = File_LoadFile(from, count_of(from), information.length, memory);
    if (result >= 0) {
        result = File_SaveFile(to, count_of(to), information.length, memory);
    }
    Store_SystemDeallocate(memory);
    return result < 0 ? result : File_SetFileInformation(to, count_of(to), &information, &date);
}

static void paste(void)
{
    struct file_information information;
    struct time_stamp date;
    char path[FILES_PATH];
    const char *name = files.copied;

    for (uint32_t i = 0; files.copied[i] != 0; i++) {
        name = files.copied[i] == '.' ? &files.copied[i + 1] : name;
    }
    if (files.copied[0] == 0) {
        files_say("Copy a file first");
    } else if (files.path[0] == 0 || !files_join(path, name)) {
        files_say("It can't go here");
    } else if (File_GetFileInformation(&information, &date, path, count_of(path)) >= 0) {
        files_say("There is a file with that name here already");
    } else {
        const result_t result = copy(files.copied, path);

        if (result < 0) {
            say_error(result);
        } else {
            files_say("Copied");
        }
        files_read();
    }
}

/* ---- Buttons ---- */

/* Has the user type a name, or agree. */
static void begin(enum files_mode mode, const char *typed)
{
    files.mode = mode;
    String_CopyCC(typed, count_of(typed), files.typed, sizeof files.typed);
}

void files_press(enum files_button button)
{
    const struct files_item *item = chosen_item();
    const bool is_file = item && item->kind != FILES_DISC;

    files.message[0] = 0;
    files.mode = FILES_BROWSING;
    if (button == FILES_UP) {
        files_go_up();
    } else if (button == FILES_PASTE) {
        paste();
    } else if (button == FILES_NEW) {
        if (files.path[0] == 0) {
            files_say("Open a disc first");
        } else {
            begin(FILES_MAKING, "");
        }
    } else if (!is_file) {
        files_say("Choose a file first");
    } else if (button == FILES_RENAME) {
        begin(FILES_RENAMING, item->name);
    } else if (button == FILES_DELETE) {
        begin(FILES_DELETING, item->name);
    } else if (item->kind == FILES_DIRECTORY) {
        files_say("Directories can't be copied yet");
    } else if (files_join(files.copied, item->name)) {
        files_say("\"Paste\" copies it to the directory that is shown then");
    }
}

void files_finish(void)
{
    const struct files_item *item = chosen_item();
    const enum files_mode mode = files.mode;
    char old[FILES_PATH];
    char new[FILES_PATH];
    result_t result = 0;

    files.mode = FILES_BROWSING;
    if (files.typed[0] == 0 || !files_join(new, files.typed) ||
        (mode != FILES_MAKING && (!item || !files_join(old, item->name)))) {
        return;
    }
    if (mode == FILES_MAKING) {
        result = File_CreateDirectory(new, count_of(new));
    } else if (mode == FILES_RENAMING) {
        result = File_RenameFile(old, count_of(old), new, count_of(new));
    } else {
        result = File_DeleteFile(old, count_of(old));
    }
    if (result < 0) {
        say_error(result);
    }
    files_read();
    for (uint32_t i = 0; i < files.count && mode != FILES_DELETING && result >= 0; i++) {
        if (String_EqualNoCaseCC(files.items[i].name, FILES_NAME, files.typed,
                                 count_of(files.typed))) {
            files_choose(i);
        }
    }
}
