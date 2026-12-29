/* The file browser's list: the discs, or what is in a directory. */
#include "files.h"
#include "../../decompile/panos/file.h"
#include "../../decompile/panos/machine.h"

struct files files;

static uint32_t count_of(const char *text)
{
    return String_LengthS(text) + 1;
}

/* ---- Paths ---- */

bool files_join(char *to, const char *name)
{
    if (String_LengthS(files.path) + String_LengthS(name) + 2 > FILES_PATH) {
        return false;
    }
    String_ConcatCC(files.path, count_of(files.path), ".", 1, to, FILES_PATH);
    String_ConcatCC(to, FILES_PATH, name, count_of(name), to, FILES_PATH);
    return true;
}

void files_choose(uint32_t item)
{
    const uint32_t rows = files_rows();

    files.chosen = item < files.count ? item : (uint32_t)FILES_MOST;
    if (item >= files.count) {
        return;
    }
    if (item < files.first) {
        files.first = item;
    } else if (item >= files.first + rows) {
        files.first = item - rows + 1;
    }
}

/* ---- What a file is ---- */

/* It is known by its extension. A file without one is taken for a text, as most are. */
static enum files_kind kind_of(const char *name)
{
    static const char *const texts[] = {
        "c", "h", "pas", "f77", "asm", "lsp", "txt", "text", "lis", "map", "mod", "def", "src",
    };
    uint32_t dash = 0;

    if (!String_FindS(name, '-', &dash)) {
        return FILES_TEXT;
    }
    const char *extension = name + dash + 1;
    if (String_EqualNoCaseCC(extension, count_of(extension), "rif", 4) ||
        String_EqualNoCaseCC(extension, count_of(extension), "cmd", 4)) {
        return FILES_PROGRAM;
    }
    for (uint32_t i = 0; i < sizeof texts / sizeof *texts; i++) {
        if (String_EqualNoCaseCC(extension, count_of(extension), texts[i], count_of(texts[i]))) {
            return FILES_TEXT;
        }
    }
    return FILES_OTHER;
}

/* ---- Reading ---- */

static struct files_item *add(const char *name, uint32_t length, enum files_kind kind)
{
    static const struct files_item empty;

    if (files.count == FILES_MOST) {
        return 0;
    }
    struct files_item *item = &files.items[files.count];
    files.count++;
    *item = empty;
    String_CopyCC(name, length, item->name, sizeof item->name - 1);
    item->kind = kind;
    return item;
}

/* Finds the discs by asking for the root of each that there could be. */
static void read_discs(void)
{
    enum {
        DRIVES = 4,
    };

    static const char *const devices[] = {"adfs", "host", "pfs"};
    static const char *const owners[] = {"Acorn's", "a PC's, with FAT", "Pantheon's own"};
    struct file_information information;
    struct time_stamp date;

    for (uint32_t i = 0; i < DRIVES * sizeof devices / sizeof *devices; i++) {
        const char *device = devices[i / DRIVES];
        const char *owner = owners[i / DRIVES];
        const char rest[] = {':', ':', (char)('0' + (i % DRIVES)), '.', '$', 0};
        char name[FILES_NAME];

        String_ConcatCC(device, count_of(device), rest, sizeof rest, name, sizeof name);
        if (File_GetFileInformation(&information, &date, name, count_of(name)) < 0) {
            continue;
        }
        struct files_item *item = add(name, count_of(name), FILES_DISC);
        if (item) {
            String_CopyCC(owner, count_of(owner), item->date, sizeof item->date);
        }
    }
}

static void add_entry(const char *name, uint32_t length,
                      const struct directory_information *information)
{
    char date[24] = "";
    uint32_t date_length;

    struct files_item *item = add(name, length, FILES_DIRECTORY);
    if (!item || information->is_directory != 0) {
        return;
    }
    item->kind = kind_of(item->name);
    item->length = information->file.length;
    if ((information->date.low | information->date.high) != 0 &&
        TimeAndDate_StandardTimeOfBinaryTime(date, sizeof date, &date_length, &information->date) >=
            0) {
        String_CopyCC(date, 16, item->date, sizeof item->date); /* without the seconds */
    }
}

static void read_directory(void)
{
    struct directory_information information;
    char name[FILES_PATH];
    uint32_t length;
    address_t handle;
    const result_t count = File_InitDirRead(&handle, files.path, count_of(files.path), 1, 0, "", 1);

    if (count < 0) {
        files_say("This directory can't be read");
        return;
    }
    /* Directories come first, and then the rest. */
    for (uint32_t i = 0; i < 2 * (uint32_t)count; i++) {
        const bool wants_directory = i < (uint32_t)count;
        const uint32_t number = (i % (uint32_t)count) + 1;

        if (File_GetDirEntry(name, sizeof name, &length, &information, number, handle) >= 0 &&
            (information.is_directory != 0) == wants_directory) {
            add_entry(name, length, &information);
        }
    }
    (void)File_EndDirRead(handle);
}

void files_read(void)
{
    char chosen[FILES_NAME] = "";

    if (files.chosen < files.count && files.chosen < FILES_MOST) {
        String_CopyCC(files.items[files.chosen].name, FILES_NAME, chosen, sizeof chosen);
    }
    files.count = 0;
    files.chosen = FILES_MOST;
    if (files.path[0] == 0) {
        read_discs();
    } else {
        read_directory();
    }
    for (uint32_t i = 0; i < files.count && i < FILES_MOST && chosen[0] != 0; i++) {
        if (String_EqualNoCaseCC(files.items[i].name, FILES_NAME, chosen, FILES_NAME)) {
            files_choose(i);
        }
    }
    if (files.first >= files.count) {
        files.first = 0;
    }
}

void files_go(const char *path)
{
    String_CopyCC(path, count_of(path), files.path, sizeof files.path);
    files.chosen = FILES_MOST;
    files.first = 0;
    files.message[0] = 0;
    files_read();
}

/* The directory that it came out of is then the one that is chosen. */
void files_go_up(void)
{
    char old[FILES_PATH];
    uint32_t dot = 0;

    if (files.path[0] == 0) {
        return;
    }
    String_CopyCC(files.path, sizeof files.path, old, sizeof old);
    for (uint32_t i = 0; old[i] != 0; i++) {
        dot = old[i] == '.' ? i : dot;
    }
    const bool is_root = old[dot + 1] == '$';
    files.path[is_root ? 0 : dot] = 0;
    files_go(files.path);
    const char *name = is_root ? old : old + dot + 1;
    for (uint32_t i = 0; i < files.count; i++) {
        if (String_EqualNoCaseCC(files.items[i].name, FILES_NAME, name, count_of(name))) {
            files_choose(i);
        }
    }
}
