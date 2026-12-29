# Windows for programs that are compiled in Panos

A C program that is compiled in one of the boxes can open windows, draw in them, and use the mouse. It needs `window-h`, and nothing has to be linked with it.

The disc `host:` has that file and two examples. In any box:

```
.swd host:$
cc hello
link hello
hello
```

`clock` is the other. **A double click on `hello-rif` in Files does the same**, and then there is only its window: no prompt, and no Panos screen. If the program prints something or reads a key, it gets a screen for that. [shape.md](shape.md) has the details.

## What there is

`window-h` lists the procedures, and in this repository it is [panos/window.h](../panos/window.h). A whole program can be as short as this:

```c
#include "window-h"

main()
{
    struct window_event event;
    int w;

    w = window_open("My window", 300, 200, WINDOW_CAN_CLOSE);
    window_block(w, 0, 0, 300, 200, 0xFFFFFF);
    window_line(w, 20, 20, 280, 180, 3, 0xD02020);
    window_changed(w);
    do
        window_next_event(&event, 1000);
    while (event.kind != WINDOW_CLOSING);
}
```

- **Nothing is shown until `window_changed`.** So draw everything, and then call it once.
- **The x asks.** The program gets `WINDOW_CLOSING`, and ends if it wants to.
- **A new size asks too.** After `WINDOW_SIZED`, call `window_accept_size` and draw again.
- **All a program's windows close when it ends**, even if it goes wrong. Escape in Panos's own window ends it. In the program's window, Escape is a key like any other.
- **For animation**, call `window_next_event(&event, 4)` between pictures. It waits for 4 hundredths of a second, or less if something happens.
- **Every dot** can be reached with `window_dots`. The dot at `x`, `y` is `dots[y * window_row(w) + x]`. Ask again after `window_accept_size`.

## Native, and not 32016

In Pantheon `cc`, `pascal` and `link` make x86 code from the start. `pc:native off` has them make 32016 programs. Those run as before, in the box's Panos window, but they can't open windows of their own.

Pascal programs can't either, yet: the procedures are there, but their texts have another form.

## What else such a program can use

It has all of Acorn's C library, and the options `-input` and `-output`, so it can be joined to a [pipe](../README.md). It can also call Panos's own procedures, by declaring them `asm`. The port's [native.md](https://github.com/drdpj/panos/blob/main/docs/native.md) has more about both.

## How it works

`box/window_library.c` has the procedures. The loader finds them by name when a program starts, as it finds `printf`. They are thin: each calls `windows/`, which the monitor and the paint program use as well.
