# Introduction

## What Pantheon is

Pantheon runs several copies of Acorn's Panos at once, on a PC or a Raspberry Pi. Each has a **box** of its own, with its own memory, its own picture and a share of the processor. If a program goes wrong it can only spoil its own box, and the others go on as if nothing had happened.

Around the boxes there is a desktop, with windows, a mouse and a dock from which programs are started. Every program there is a Panos program, but Panos only shows itself when a program needs it. Paint, for example, is just a window to draw in.

This guide is about using Pantheon. It says enough about Panos to begin with. Acorn's own *Panos Guide to Operations* describes that in full, and nearly all of it is true here too.

## What is needed

Pantheon is an experiment, and so far it has only been run in an emulator, QEMU. That can be any PC with QEMU 8 or later. QEMU can pretend to be a PC, a Raspberry Pi 3 or a Pi Zero, and Pantheon works on all three.

It has not been tried on a real Raspberry Pi yet. Section 2.2 says what to put on a memory card for one.

## Conventions in this guide

What you type and what the machine writes looks like this. The arrow is Panos's prompt, so it is not typed:

```
-> pc:echo hello
hello
```

End each command with Return. Capitals and small letters mean the same, both in commands and in the names of files.

Words in capitals stand for something of your own. In `pc:cat FILE`, put the name of a file in place of `FILE`. Keys have the names that a PC gives them: Return, Escape, Alt, F12.

## How this guide is organised

- Chapter 2 starts Pantheon.
- Chapters 3 and 4 are about the desktop and the file browser. They need only the mouse.
- Chapters 5 to 7 are about the prompt, discs and files, and joining programs together.
- Chapter 8 compiles programs in C and Pascal.
- Chapter 9 says what to do when something goes wrong.
- The appendices list the commands, the keys and the kinds of file.

# Starting

## On a PC

Build Pantheon as its README describes, or have somebody do it for you. Then, in its directory on Windows, type `try.cmd`. A window opens, and after a second or two the desktop appears in it.

The first time, this makes three discs and keeps them. What you save is there the next time.

| Disc | Name | Holds |
|---|---|---|
| 0 | `adfs:` | Acorn's disc, with Panos and its programs |
| 1 | `host:` | Two examples, and room for work of your own |
| 2 | `pfs:` | Nothing, until you format it: see Chapter 6 |

If the C99 compiler has been built, there is a fourth disc with that. Chapter 8 is about it. The fourth disc is made again each time that Pantheon is built, so keep nothing of your own there.

## On a Raspberry Pi

`try_pi.cmd` starts Pantheon as a Raspberry Pi 3, and `try_pi.cmd zero` as a Pi Zero. Both use one memory card, which holds Acorn's disc and the examples.

For a real one, take a card that starts Raspberry Pi OS and copy to it what is in `build/pantheon/card`, and Acorn's disc with the name `panos.dat`. The card itself is then `host:`. Plug in the keyboard and the mouse before you switch it on.

A Raspberry Pi has no clock that goes on without power. The dock says *no clock* until you set the date:

```shown
-> set date
```

## Ending

Nothing needs to be shut down. If you have been writing to `pfs:`, first type:

```
-> pc:sync
```

This writes at once what Pantheon is still keeping in memory. Without it, wait ten seconds. The discs are whole whenever the power goes, but the last changes could be missing.

Then close QEMU's window. Its title bar tells you how to get the mouse out, if QEMU has taken it.

# The desktop

## A first look

![The desktop. The dock is on the right, and Paint is a tile at the bottom left.](../desk.png)

At first there is one window, with Panos in it, and the dock on the right. Windows can lie over each other. The one in front has the brighter title, and gets what is typed.

## Windows

| To | Do this |
|---|---|
| Bring one to the front | Click anywhere on it |
| Move it | Drag its title |
| Change its size | Drag the corner at the bottom right, if there are lines in it |
| Make it small | Click the line in its title. It becomes a tile at the bottom of the screen |
| Get it back | Click the tile |
| Make it as large as it can be | Click the square. Another click puts it back |
| Close it | Click the red x |

A tile shows a small picture of its window, and goes on doing so. You can watch a compiler finish its work without opening the window again.

The window of a Panos box can't change its size, as Panos has no idea that it is in a window. F12 gives it the whole screen, and F12 again puts it back.

Closing a Panos window ends its box, and whatever was running there.

## The dock

| Tile | Is |
|---|---|
| Panos | A box with Acorn's Panos, and its prompt: Chapter 5 |
| Files | The file browser: Chapter 4 |
| Edit | Acorn's editor |
| Paint | A program for drawing with the mouse |
| Monitor | What each box is doing, and how much memory it has |

A click on one brings its window to the front, or starts the program if it isn't running. **The right button always starts another.**

A lamp on a tile says that the program is running. The last tile is a clock.

There can be as many boxes as there is memory for. On a PC with 256 megabytes that is far more than the screen has room for.

## Paint

The left button draws, and the right button rubs out. Click a colour at the top to choose it. The keys 1 to 9 set how thick the line is, and C clears the picture.

A picture can't be saved. Paint is there as an example, for people who write programs with windows.

## From the keyboard

| Key | Does |
|---|---|
| F11 | Brings the window at the back to the front, so several presses go through them all |
| Alt and 1 to 9 | Brings that box to the front |
| F12 | Gives Panos the whole screen, or stops that |
| Alt and K | Stops the box in front at once, whatever it is doing |

## When a box has stopped

The window of a box that has stopped says so, and why. Press Return in it to start the box again, or close it with the x.

Other boxes don't notice. What the box had saved on a disc is still there. What it only had in memory is lost.

# The file browser

## Looking around

![Files, with one of the directories of Acorn's disc.](files.png)

Click *Files* in the dock. It begins with a list of the discs. A double click opens one, and then the directories in it. The button *Up* goes back.

What a double click does with a file depends on its kind, which is at the end of its name after a dash:

| Kind | A double click |
|---|---|
| A directory | Opens it |
| A program, `-rif`, or commands, `-cmd` | Runs it, in a box of its own |
| A text, such as `-txt` or `-c` | Opens it in Acorn's Edit, in a new box |

**A program that has windows shows only those.** One that prints something, or waits for a key, gets a Panos screen when it does. When that program has ended, the prompt is there, so that you can read what it said and go on typing. If nothing was printed, nothing is left.

Leaving Edit closes its window. Shift with F3 leaves it, and then Y and Return.

You can also type the first letters of a name to choose it, and then press Return.

## Changing things

Choose a file with one click, and then use a button:

| Button | Does |
|---|---|
| New directory | Asks for a name, and makes one |
| Rename | Asks for another name |
| Delete | Asks first. A directory must be empty |
| Copy | Remembers the file |
| Paste | Puts a copy in the directory that is shown now, which can be on another disc |

Files can copy one file at a time, of up to about 14 megabytes. It can't copy a whole directory.

## The same from the keyboard

The arrows and Page Up and Page Down move about, Return opens, Backspace goes up and Delete deletes. F5 reads the directory again. Files also does that each time you bring it to the front, so it shows what other boxes have done meanwhile.

# Using Panos

## The prompt

A Panos box begins with this:

```shown
Panos 1.40 in C, on Pantheon: box 1
Type help for Acorn's programs, and pc:help for
Pantheon's and the keys
->
```

At the arrow you type the name of a program, and what it needs. When it has done its work, the arrow is there again. Escape stops a program that listens to it, and Alt with K stops the whole box.

There are three kinds of command, and it helps to know which is which:

- **Acorn's programs** are on Acorn's disc. Type just the name: `copy`, `edit`, `cc`. `help` lists them.
- **Pantheon's own** are in a place called `pc:`, and need that in front: `pc:dir`. `pc:help` lists them.
- **The prompt's commands** begin with a dot. The one that you need is `.swd`, which chooses a directory. `.help` lists them.

## The names of files

The full name of a file has a disc, the directories that lead to it, and the file itself, with dots between them. `$` is the main directory of a disc:

```shown
adfs::0.$.PanosTests.cworld-c
```

- `adfs:` is the kind of disc, and `:0` says which, if there are several. Leave that out and you get the first.
- The end after the dash is the file's kind. Here it is `c`, for a program in C.
- If you leave out the disc and the directories, Panos looks in the directory that you have chosen.

A PC writes the same name with a dot before its kind. So `hello.c` on a memory card is `hello-c` in Panos.

## Choosing and listing a directory

```
-> .swd adfs::0.$.PanosTests
-> pc:dir @
```

`@` is the directory that you have chosen. `pc:dir` with another name lists that instead, and `cat` does nearly the same as Acorn did it. To go back to the disc for your own work:

```
-> .swd host:$
```

## Working with files

Make a small file, and look at it:

```
-> pc:save note-txt milk, bread
-> pc:append note-txt , cheese
-> pc:append note-txt tea
-> pc:cat note-txt
milk, bread, cheese
tea
```

`pc:save` doesn't end its line, so the first `pc:append` goes on with it. After that, each one is a line of its own.

Copy it, give the copy another name, and delete that:

```
-> copy note-txt list-txt
-> rename list-txt shopping-txt
-> delete shopping-txt
Delete 'shopping-txt'? (Y/N) : y
```

`delete` asks about each file. Answer Y or N.

A new directory:

```
-> pc:mkdir letters
-> copy note-txt letters.note-txt
-> pc:dir letters
note-txt
```

For longer texts there is Acorn's editor. `edit note-txt` opens the file, and what the function keys do is shown on its screen.

## Asking a program about itself

Nearly all of Acorn's programs explain themselves. This is about `copy`, and shows what can be typed after its name:

```
-> copy -help
Copies files, directories and/or devices.
```

`-output` sends what a program writes to a file, in place of the screen:

```
-> cat host:$ -output list-txt
```

# Discs and files

## Which discs there are

```
-> pc:discs
0  ADFS  31680  KB
1  FAT16
2  of no known kind
```

This gives each disc a number, and says what kind it is and how large. The commands of this chapter want that number.

| Name | Is | Good for |
|---|---|---|
| `adfs:` | Acorn's own kind | Panos and its programs |
| `host:` | A disc or card as PCs have them, FAT | Exchanging files with other computers |
| `pfs:` | Pantheon's own kind | Your work |

`pfs:` is the safest place. **It is whole whenever the power goes.** It writes to the disc as little as possible, which makes a memory card last longer, and it can repair itself.

## A new disc

To format a disc is to make it an empty `pfs:`. **Everything that was on it is lost.** So find its number first, with `pc:discs`. Then:

```
-> pc:format 2
Everything on this disc would be lost: 2
If that is right, type it again with "yes" after
```

If that is right:

```
-> pc:format 2 yes
2  PFS
```

Now `pfs:` is there, in every box and in Files:

```
-> pc:mkdir pfs:$.Work
-> copy note-txt pfs:$.Work.note-txt
-> pc:dir pfs:$.Work
note-txt
```

Pantheon won't format a disc that has files of Acorn's kind or a PC's kind on it, so those can't be lost by mistake.

On a Raspberry Pi there is only the memory card. There `pfs:` is a large file on the card with the name `pantheon.pfs`, and its number is 5.

## Is a disc all right?

```
-> pc:check 2
Nothing is wrong
```

This reads the whole disc and changes nothing. If something is wrong it says what. This puts right what can be:

```
-> pc:repair 2
```

If a part of the disc can't be read any more, a file may have zeros in its place.

## When another box has the file

Two boxes can read the same file. But **while a program in one box has a file open, the others can only read it.** They can't change it, delete it, or give it another name, and get this error:

```shown
In use elsewhere
```

Wait until the program has finished with it, or close that box. Then it works.

A file of up to 2 kilobytes that is only being read is an exception. Panos has all of it in memory by then, so the others may do as they like.

# Joining programs together

## Pipes

A pipe takes what a program writes in one box to a program that reads in another. It has a name that begins with `pipe:`, and the rest is up to you. In one box, type:

```shown
-> pc:type pipe:news
```

It waits, as nothing has come yet. Start another Panos, with the right button on the dock, and type there:

```shown
-> cat adfs::0.$.PanosTests -output pipe:news
```

The list appears in the first box.

- It doesn't matter which side begins. The reader waits for something to read, and the writer waits when the pipe is full, at 32 kilobytes.
- When the writer has finished, the reader comes to the end, as with a file.
- Acorn's programs, and those that you compile, can write to a pipe with `-output` and read from one with `-input`.

`copy` can't write to a pipe with the name that it is given, as it takes that for a directory. Use `-output`.

# Writing programs

## Which compiler?

| Command | Language | Where |
|---|---|---|
| `pcc` | C as it is today: C99, and much of C11 | A PC, and a Pi |
| `cc` | C as it was in 1986, by Acorn | A PC and a Raspberry Pi |
| `pascal` | Pascal, by Acorn | A PC and a Raspberry Pi |

All three make programs in the processor's own code. Acorn's disc also has Fortran 77, Lisp and an assembler. Those make programs for the 32016, which Pantheon runs in an interpreter, as it does Acorn's own programs.

## C99, with pcc

Write a program with `edit`, or with any editor on a PC. A very small one can be made at the prompt:

```pcc
-> .swd host:$
-> pc:save first-c int puts(const char *s);
-> pc:append first-c int main(void) {
-> pc:append first-c for (int i = 0; i < 3; i++) puts("Hello");
-> pc:append first-c }
-> pcc first.c
-> first
Hello
```

**With pcc, names have a dot**: `first.c` is the file that Panos calls `first-c`. Panos looks for options of its own in all that you type, and it would take the `-c` for one.

| Command | Makes |
|---|---|
| `pcc one.c` | A program, `one-rif` |
| `pcc one.c two.c +o both.rif` | A program from two files, with a name of its own |
| `pcc one.c +c` | An object, `one-o`, to be joined with others later |
| `pcc one.c +S` | Assembly language, `one-s` |
| `pcc one.c +DSIZE=20` | A program, with `SIZE` defined as 20 |

The compiler can compile itself in a box, and the result is the same to the last byte.

If the prompt says that `pcc` isn't found, there is no disc with it. The page `docs/pcc.md` says how to make one.

## C and Pascal, by Acorn

These work in two steps, to compile and to link. The disc `host:` has an example:

```
-> .swd host:$
-> cc hello
-> link hello
```

Then `hello` opens a window that says where the pointer is. The other example is `clock`. In Files, a double click on `hello-rif` starts it by itself.

The C is from 1986: the types of arguments come after the brackets, and the compiler doesn't know `const` or `void *`. A program in Pascal is linked with `link NAME pas`.

## Programs with windows

A program that begins with `#include "window-h"` can open windows, draw in them, and use the mouse. It works with `cc` and with `pcc`. This is a whole one:

```shown
#include "window-h"

main()
{
    struct window_event event;
    int w;

    w = window_open("My window", 300, 200,
                    WINDOW_CAN_CLOSE);
    window_block(w, 0, 0, 300, 200, 0xFFFFFF);
    window_line(w, 20, 20, 280, 180, 3, 0xD02020);
    window_changed(w);
    do
        window_next_event(&event, 1000);
    while (event.kind != WINDOW_CLOSING);
}
```

Nothing is shown until `window_changed`, so draw everything first. `docs/panos-programs.md` lists the procedures.

# When something goes wrong

## What the messages mean

| Message | Means |
|---|---|
| `not found` | There is no program or file with that name. Is the right directory chosen? |
| `Keyword ... not known` | Panos took a word with a dash for an option. With `pcc`, use a dot and a plus |
| `In use elsewhere` | Another box has the file open |
| `Locked` | The file is protected. `access` changes that |
| `Disc full` | Delete something, or use another disc |
| `Directory not empty` | Delete what is in it first |
| `The program needs something that isn't in it` | A procedure is missing. Its name comes next |

## A program that doesn't end

Press Escape. If the program takes no notice, press Alt and K. That stops the whole box, and Return starts it again. If its window isn't in front, click on it first.

## Nothing happens when a program is started

There may be no box left. Open Monitor to see them, and close one.

## A disc that isn't there

`pc:discs` shows what Pantheon has found. A disc *of no known kind* is one that has not been formatted, or one that is badly damaged. Try `pc:repair` before `pc:format`, if there was something on it.

## A disc that is full of faults

Copy what can still be read to another disc, and format it again. `pc:check` names the files that are damaged.

# A Commands

## Acorn's

| Command | Does |
|---|---|
| `access` | Changes who may write to a file |
| `cat` | Lists a directory |
| `cc`, `pascal`, `f77`, `asm32`, `lisp` | Compile C, Pascal, Fortran and assembly language, and run Lisp |
| `configure` | Sets what Panos begins with |
| `copy` | Copies files |
| `create` | Makes an empty file |
| `delete` | Deletes files |
| `edit` | Edits a text |
| `help` | Lists these |
| `link` | Joins what a compiler made into a program |
| `rename` | Gives files another name |
| `set` | Sets the date, and Panos's variables |
| `show` | Shows them |
| `star` | Gives a command to the BBC Micro's side |

## Pantheon's

| Command | Does |
|---|---|
| `pc:append FILE TEXT` | Adds text to the end of a file, and ends the line |
| `pc:cat FILE` | Shows a file |
| `pc:check N` | Looks for faults on a disc, and changes nothing |
| `pc:dir DIRECTORY` | Lists a directory |
| `pc:discs` | Lists the discs, with their numbers |
| `pc:echo TEXT` | Writes the text |
| `pc:format N yes` | Makes an empty `pfs:`, and loses all that was there |
| `pc:help` | A page of help |
| `pc:mkdir DIRECTORY` | Makes a directory |
| `pc:native off` | Has the compilers make programs for the 32016. `pc:native` is the opposite |
| `pc:repair N` | Puts right what can be |
| `pc:save FILE TEXT` | Makes a file with this text in it |
| `pc:sync` | Writes at once what is still in memory |
| `pc:type FILE` | Shows a file or a pipe, as it comes |
| `.swd DIRECTORY` | Chooses the directory to work in |

# B Keys

| Key | Does |
|---|---|
| F11 | Brings the window at the back to the front |
| F12 | Gives Panos the whole screen, or stops that |
| Alt and 1 to 9 | Brings a box to the front |
| Alt and K | Stops the box in front |
| Return | Starts it again, if it has stopped |
| Escape | Stops a program, if that listens |
| F5 | In Files: reads the directory again |
| Delete, Backspace | In Files: deletes, and goes up |
| 1 to 9, C | In Paint: how thick a line is, and clears |

# C Kinds of file

| End | Is |
|---|---|
| `-aof` | An object for the 32016, or one that Acorn's compilers made |
| `-c`, `-h` | A program in C, and what it includes |
| `-cmd` | Commands for the prompt |
| `-o` | An object that `pcc` made |
| `-pas` | A program in Pascal |
| `-rif` | A program that can be run |
| `-s` | Assembly language that `pcc` made |
| `-txt` | A text |
