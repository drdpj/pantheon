/* The commands that a box has, beside those of the port. They are files in "pc:", as those are. The
   ones about discs are in pfs_commands.c. */
#include "../../decompile/system/prompt.h"
#include "box.h"
#include "discs.h"

/* Says what there is, and where. */
static void show_help(const char *argument)
{
    static const char *const lines[] = {
        "ACORN'S PROGRAMS are in adfs::0.$.PanosLib. Type just the name:",
        "  cat  copy  rename  delete  create  access  show  edit  star  configure",
        "  cc  pascal  f77  asm32  lisp  link     and pcc, for C99, if a disc has it",
        "  help        lists them, and \"help copy\" is about one",
        "  .help       the prompt's own commands, such as .swd to change directory",
        "",
        "PANTHEON'S are in pc:, and need that in front:",
        "  pc:dir pc:  lists them all",
        "  pc:cat FILE     pc:dir DIRECTORY     pc:mkdir DIRECTORY     pc:save FILE TEXT",
        "  pc:paint    draws with the mouse",
        "  pc:discs    what discs there are, with a number for each",
        "  pc:format N yes     pc:check N     pc:repair N     pc:sync",
        "",
        "FILES: adfs: is Acorn's disc, host: a PC's (FAT), pfs: Pantheon's own.",
        "  pipe:NAME joins a program in one box to a program in another.",
        "  To try things: .swd adfs::0.$.PanosTests, then cat",
        "",
        "THE DOCK, on the right: a click shows a program or starts it, and the right button",
        "  starts another. In Files, a double click opens something.",
        "",
        "KEYS: F11 next window   F12 whole screen   Alt+1 to Alt+9 choose a box",
        "  Alt+K stops the front box, and Return starts it again. Escape stops a program",
    };

    (void)argument;
    for (uint32_t i = 0; i < sizeof lines / sizeof *lines; i++) {
        prompt_put(lines[i]);
        prompt_put("\n");
    }
}

void box_commands_start(void)
{
    static const struct prompt_command commands[] = {
        {"help", show_help, false},        {"discs", command_show_discs, false},
        {"format", command_format, false}, {"check", command_check, false},
        {"repair", command_repair, false}, {"sync", command_sync, false},
        {"paint", command_paint, false},
    };

    prompt_add_commands(commands, sizeof commands / sizeof *commands);
}
