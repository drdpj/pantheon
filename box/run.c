/* A box for one program, which the file browser or the dock has started. calls.h says what its
   command is like. The program runs as it would from the prompt, but there is no prompt to see. */
#include "box.h"
#include "../../decompile/hardware/hardware.h"
#include "../../decompile/panos/command.h"
#include "../shared/ask.h"

/* Obeys part of the command as a line, with another text in front. */
static result_t obey(const char *before, const char *line, uint32_t length)
{
    char whole[COMMAND_SIZE + 8];
    const uint32_t count = String_LengthS(before);

    String_CopyCC(before, count, whole, sizeof whole);
    String_CopyCC(line, length, whole + count, (uint32_t)sizeof whole - count);
    return Command_InterpretString(whole, count + length);
}

static uint32_t line_length(const char *line)
{
    uint32_t length = 0;

    while (line[length] != 0 && line[length] != '\n') {
        length++;
    }
    return length;
}

/* If something went wrong, that is on the screen now, and the user should be able to read it. */
void run_program(void)
{
    const char *directory = shared_page()->command;
    const uint32_t length = line_length(directory);
    const char *line = directory + length + (directory[length] != 0 ? 1 : 0);
    const bool ends_with_program = line[0] == '!';

    Command_Initialise();
    Command_Begin();
    choose_native();
    screen_begin();
    line += ends_with_program ? 1 : 0;
    if (length != 0) {
        (void)obey(".swd ", directory, length);
    }
    const result_t result = obey("", line, line_length(line));
    if (!screen_is_shown() || (ends_with_program && result >= 0)) {
        hardware_stop();
    }
}
