# Windows: a sketch

**None of this works yet.** `windows/window.h` is what a program would call. This page says why it is like that, and what it would take.

## What it is for

- New programs, which can have several windows of any size, with the pointer.
- Panos, whose picture of 640 by 512 becomes one window. Its programs don't change, and don't know.

## How it works

**The box draws, and the kernel shows.** A window's picture is memory that both can reach, as the picture of a box is now. The program draws there with whatever code it likes, then says which area has changed. There are no calls for lines or text: those belong in a library that a program is linked with. So the kernel stays small, and a mistake in drawing can only hurt its own box.

**Only the kernel knows where windows are.** A program isn't told its window's place on the screen, or what is on top of it. So it can't look at another box's windows, or draw over them.

**Events are taken from a queue.** The kernel only interrupts a box now for the timer and keys, as Panos expects. A new program asks for its events when it is ready, and waits if there are none. It never has to deal with being interrupted.

**The box agrees to a new size.** When the user drags an edge, the kernel asks with `WINDOW_SIZED`. Until the box calls `window_accept_size`, the old picture is shown in the new frame. So nobody sees half a picture, and a program that is busy holds up nobody else.

**A program can't take the keyboard.** `window_choose` only works for a box that has the keyboard already. Otherwise a program could come to the front while a password is being typed.

## An example

```c
static const struct window_description description = {
    .title = "Hello", .width = 320, .height = 200, .format = WINDOW_COLOURED, .flags = WINDOW_CAN_CLOSE,
};

void hello(void)
{
    const window_t window = window_open(&description);
    struct window_event event = {0};

    if (window < 0) {
        return;
    }
    draw(window); /* window_picture, then window_changed */
    while (event.kind != WINDOW_CLOSING) {
        window_wait_event(&event, UINT32_MAX);
    }
    window_close(window);
}
```

## What the kernel needs

| Part | Now | For windows |
|---|---|---|
| `picture.c` | Four pictures in fixed places | A list of windows from front to back, and which areas have to be drawn again |
| `front.c` | One box in front | One window in front, frames that can be dragged, and which window the pointer is over |
| `space.c` | One shared piece in each box | Another for each window, which comes and goes |
| `calls.c` | 17 calls | About 10 more, and copying events out of a queue |
| A new file | | The mouse: PS/2, whose interrupt is number 12 |

The largest part is drawing windows that cover each other. The simplest way is to draw every window from back to front into a picture of the screen, and copy the areas that changed. At 1304 by 1036 that is 5 MB for a whole screen, so the areas matter.

## In what order

1. The mouse, and a pointer on the screen as it is now.
2. Each box's picture as a window that can be moved. This needs nothing new from the boxes.
3. `window_open`, drawing and events, with the monitor as the first program to use them.
4. Resizing, and menus.
5. A library for drawing text, lines and buttons.

## Still to decide

- **What it looks like.** Nothing here depends on that, as the kernel draws all the frames.
- **How a Panos program opens windows.** A device such as `window:` would let it write text to one. Pictures would need a new module that programs can import, as they import `BBC` now.
- **Copying and pasting.** A pipe with a name that everyone knows may be enough.
- **Who may send a message to whom.** In the sketch, anyone can send to anyone.
