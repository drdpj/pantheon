# Windows

`windows/window.h` is what a program calls. This page says how it works, why it is like that, and what isn't there yet.

## Two kinds of window

- **A program's own.** It opens as many as it likes, up to 16, of any size from 64 by 64 to 1600 by 1024. The monitor and the paint program do this.
- **The Panos screen.** Panos draws as a BBC Micro does and knows nothing about windows. So the kernel has a window for its screen, looks for what has changed in it, and sends the keyboard's bytes as a PC would. A program that was started from Files or the dock has none until it needs one: [shape.md](shape.md) says when.

A box that has stopped has a window of the second kind too, which says why.

## How it works

**The box draws, and the kernel shows.** A window's picture is memory that both can reach. The program draws there with whatever code it likes, then says which area has changed. There are no calls for lines or text: those are in `windows/draw.c`, which a program is linked with. So the kernel stays small, and a mistake in drawing can only hurt its own box.

**Only the kernel knows where windows are.** A program isn't told its window's place on the screen, or what is on top of it. So it can't look at another box's windows, or draw over them.

**Events are taken from a queue.** The kernel never interrupts these programs. They ask for events when they are ready, and wait if there are none. If a program is busy, movements of the pointer are joined into one, and there is always room to say that a key or button was let go.

**The box agrees to a new size.** When the user pulls the corner, the frame changes at once, with the old picture in it. When the button is let go, the program gets `WINDOW_SIZED`. It calls `window_accept_size`, and draws. A program that is busy holds up nobody else.

**The kernel looks after the buttons on a frame.** A window that the user makes small becomes a tile at the bottom of the screen, with a small picture of what it would show now. The program isn't told, and can go on drawing. One that is made as large as it can be gets `WINDOW_SIZED`, as if its corner had been pulled. Only the x is for the program: `WINDOW_CLOSING`. For Panos, which knows nothing of windows, the x ends the box.

**A program can't take the keyboard.** `window_choose` only works for a box that has the keyboard already, and a new window opens behind the front one unless it is from the same box, or the user has just started that box and hasn't chosen another window since. Otherwise a program could take what is being typed to another.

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

This is for what is part of Pantheon, such as `box/paint.c`. **A new program is better as an ordinary one for Panos**, which has the same windows with [other names](panos-programs.md), needs no change here, and can be compiled in a box.

## In the kernel

| File | Does |
|---|---|
| `window.c` | Which windows there are, and where |
| `window_order.c` | Which are shown, which is in front, and which has the keyboard |
| `tile.c` | Those that the user has made small |
| `window_calls.c` | The calls, with every argument checked |
| `screen.c` | Remembers which areas have changed, and draws those again, 50 times in a second |
| `frame.c`, `picture.c` | What is in each row of a frame, and of the picture inside |
| `pointer.c` | The pointer, and moving, stretching and closing with it |
| `mouse.c` | The mouse. In QEMU and VMware it follows the pointer outside, so that isn't caught |
| `events.c` | A queue of events for each box |

The screen is drawn a row at a time, from what is behind to what is in front, and a row is only copied to the video chip when it is finished. So nothing flickers.

## Not yet

- **Menus.** One needs a window with no frame, which goes when another is chosen, and a way to say where it should be.
- **A library of buttons and lists** beside `draw.c`. `box/files_draw.c` has its own.
- **Windows for 32016 programs, or for Pascal.** Native C programs that are compiled in Panos [can have them](panos-programs.md).
- **Copying and pasting**, and messages between programs. A pipe with a name that everyone knows may be enough for the first.
- **Keyboards that aren't British.**
