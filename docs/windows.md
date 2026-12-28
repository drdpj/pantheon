# Windows

`windows/window.h` is what a program calls. This page says how it works, why it is like that, and what isn't there yet.

## Two kinds of window

- **A program's own.** It opens as many as it likes, up to 16, of any size from 64 by 64 to 1280 by 1024. The monitor and the paint program do this.
- **The picture of a box with Panos.** Panos draws as a BBC Micro does and knows nothing about windows. So the kernel has a window for that picture, looks for what has changed in it, and sends the keyboard's bytes as a PC would.

A box that has stopped has a window of the second kind too, which says why.

## How it works

**The box draws, and the kernel shows.** A window's picture is memory that both can reach. The program draws there with whatever code it likes, then says which area has changed. There are no calls for lines or text: those are in `windows/draw.c`, which a program is linked with. So the kernel stays small, and a mistake in drawing can only hurt its own box.

**Only the kernel knows where windows are.** A program isn't told its window's place on the screen, or what is on top of it. So it can't look at another box's windows, or draw over them.

**Events are taken from a queue.** The kernel never interrupts these programs. They ask for events when they are ready, and wait if there are none. If a program is busy, movements of the pointer are joined into one, and there is always room to say that a key or button was let go.

**The box agrees to a new size.** When the user pulls the corner, the frame changes at once, with the old picture in it. When the button is let go, the program gets `WINDOW_SIZED`. It calls `window_accept_size`, and draws. A program that is busy holds up nobody else.

**A program can't take the keyboard.** `window_choose` only works for a box that has the keyboard already, and a new window opens behind the front one unless it is from the same box. Otherwise a program could take what is being typed to another.

**Keys are named by the program's side.** The kernel says which key it was. `windows/keys.c` works out the character, for a UK keyboard. Another layout needs no change to the kernel.

## An example

```c
#include "../shared/ask.h"
#include "../windows/draw.h"

void hello(void)
{
    static const struct window_description description = {
        .title = "Hello", .width = 320, .height = 200, .format = WINDOW_COLOURED, .flags = WINDOW_CAN_CLOSE,
    };
    const struct window_area all = {0, 0, 320, 200};
    const window_t window = window_open(&description);
    struct window_event event = {.kind = WINDOW_NOTHING};
    struct window_picture picture;

    if (window < 0) {
        return;
    }
    window_picture(window, &picture);
    draw_block(&picture, all, 0xFFFFFF);
    draw_text(&picture, 16, 16, "Hello", 0x000000);
    window_changed(window, 0);
    while (event.kind != WINDOW_CLOSING) {
        window_wait_event(&event, UINT32_MAX);
    }
    window_close(window);
}
```

`paint/` is a whole program, with its `start.S`. For a new one, copy that folder, add it to `build.py` and `kernel/images.S`, and give it a line in `boxes` in `kernel/box.c`.

## In the kernel

| File | Does |
|---|---|
| `window.c` | Which windows there are, which is in front, and which has the keyboard |
| `window_calls.c` | The calls, with every argument checked |
| `screen.c` | Remembers which areas have changed, and draws those again, 50 times in a second |
| `frame.c`, `picture.c` | What is in each row of a frame, and of the picture inside |
| `pointer.c` | The pointer, and moving, stretching and closing with it |
| `mouse.c` | The mouse. In QEMU and VMware it follows the pointer outside, so that isn't caught |
| `events.c` | A queue of events for each box |

The screen is drawn a row at a time, from what is behind to what is in front, and a row is only copied to the video chip when it is finished. So nothing flickers.

## Not yet

- **Menus and buttons.** A menu needs a window with no frame, which goes when another is chosen, and a way to say where it should be. Buttons and lists belong in a library beside `draw.c`.
- **Starting programs.** Each box runs what the kernel gave it.
- **Panos programs with windows of their own.** A device such as `window:` could let one write text there. Pictures would need a new module that programs import, as they import `BBC` now.
- **Copying and pasting**, and messages between programs. A pipe with a name that everyone knows may be enough for the first.
- **Keyboards that aren't British.**
