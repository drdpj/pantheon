/* Whether there is a Panos screen. The prompt has one from the start. For any other program the
   kernel only makes a window for it, and Panos only has memory for the picture, once it is needed.
 */
#include "box.h"
#include "../../decompile/io/io_keyboard.h"
#include "../../decompile/io/io_screen.h"
#include "../../decompile/system/programs.h"
#include "../shared/ask.h"

static bool has_begun;
static bool is_shown;

bool screen_is_shown(void)
{
    return is_shown || shared_page()->program == PROGRAM_PANOS;
}

void screen_is_wanted(void)
{
    if (!has_begun || screen_is_shown() || ask(CALL_SCREEN_SHOW, 0, 0, 0, 0) < 0) {
        return;
    }
    is_shown = true;
    io_vdu_add_picture();
}

/* Panos calls this again and again while it waits for a key, and nobody can press one for a program
   that has no window. */
static void wait_for_key(void)
{
    screen_is_wanted();
    programs_serve_events();
}

void screen_begin(void)
{
    has_begun = true;
    io_waiting = wait_for_key;
}
