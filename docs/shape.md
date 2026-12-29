# The shape of Pantheon

This page is about how the parts fit together, and above all **who owns what**. The short answer:

> **The kernel owns every box. A box owns only its own memory and what it asked for, and all of that goes when the box does. Programs never do things to each other: they ask the kernel.**

## The layers

```mermaid
flowchart TB
    subgraph boxes["Boxes: as many as there is memory for"]
        panos1["Panos<br>Acorn's programs, native programs"]
        panos2["Panos"]
        files["Files"]
        program["A program<br>Panos, and no screen"]
        monitor["Monitor"]
        desk["Desk<br>the dock"]
    end
    subgraph kernel["Kernel: one for all"]
        calls["Calls: the only way in"]
        parts["Boxes and turns · memory · windows · pipes · disc lock and cache"]
    end
    subgraph machine["pc/ or pi/"]
        hardware["Starting, tables of memory, interrupts, screen, keyboard, mouse, disc"]
    end
    boxes -->|"asks: int 0x80 or svc"| calls
    calls --> parts
    parts -->|"interrupts: the clock, keys, its own mistakes"| boxes
    parts --> machine
```

| Layer | Runs with | May touch |
|---|---|---|
| The kernel, `kernel/` | All the processor's rights | Everything |
| What a box runs, such as Panos | An ordinary program's rights | Its own memory, and nothing else |
| A program that Panos runs | The same as its Panos | The same. **Panos and its programs share a box**, as they shared the 32016 |

So the line that the processor guards is around a *box*, and not around each program. A native program that goes wrong can spoil the Panos that ran it, but nothing outside that box.

## What a box is

A box is a row in the kernel's table (`struct box`), and these:

- **Memory.** 48 MB that it could use. A page only exists once it has been touched.
- **An image**: the program, which the kernel has inside itself. The part that is only read is there once, however many boxes run it.
- **Three shared pages** (`struct shared`), which both the box and the kernel can see. They have the clock, the queue of keys, and for Panos the colours and the text on its screen.
- **Registers**, for when it isn't its turn.

A box is in one of four states: free, ready, waiting or stopped. "Stopped" means that it has ended, but its window still says why. All of its memory has gone by then but for a few pages, so that Return can start it again.

**How many there can be depends on memory.** An idle Panos has about 670 KB of its own: half of that is its screen. Paint has about 1 MB, most of it the picture in its window. A box with neither has about 350 KB. So a machine with 256 MB can have 99, which is where the kernel's table ends. A new box is refused when only 2 MB are left, as those that are there may need some.

### Which programs there are

| Program | Image | Note |
|---|---|---|
| Panos | `box/` and the port | Its screen is one window, that of a BBC Micro. It doesn't know about windows, but its programs can |
| **Any other program**, such as Paint | The same | A box with Panos in it that nobody sees: the next section |
| Files | The same | It is Panos with a window in place of the prompt, so it sees files just as Panos does |
| Monitor | `monitor/` | A small program, with only the window library. It still works if Panos doesn't |
| Desk | `desk/` | The dock. Always there, in the last box |

### Every program is a Panos program

There is one kind of program, and one way to make it: a `-rif` that `pcc` or `cc` has compiled. It can be on any disc, has files, pipes and the C library from Panos, and can open windows.

**Typed at a prompt**, it runs in that box, as a program always did in Panos. **Started from Files or the dock**, it gets a box of its own (`PROGRAM_RUN`), and there is no prompt and no Panos screen. Such a box:

1. starts Panos as usual, without showing it, and obeys "!Panos". `box/run.c` does this;
2. goes to the directory that Files showed, and runs the program;
3. **gets a Panos screen only if the program wants one**: it writes something, chooses a mode, or waits for a key. `box/screen.c` finds that out. Until then there isn't even memory for the picture;
4. ends with the program, if there is no screen. If there is one, the prompt comes, so that the user can read what is there and go on. Edit asks not to have that, and its box ends when the user leaves it.

So a program with windows shows only those, one that prints has somewhere to print, and an error can always be read. A program that does none of this can't be seen at all, but the Monitor lists it.

## Who starts and ends boxes

**Only the kernel does. The others ask it to.**

| Who | Can |
|---|---|
| The kernel | Starts the desk and one Panos when the machine starts. If the desk ever stops, it starts it again within a second |
| Any box but the Monitor | Asks for a new box (`CALL_BOX_START`) |
| Any box | End itself (`CALL_STOP`), and no other |
| The user | Close any window with its x, or stop the front box with Alt+K |

**No box belongs to another.** Nothing is a parent of anything, as processes in Unix are. If Files starts a Panos and is then closed, that Panos goes on. The box that asked is told a number, and that is the end of its part.

A box can only be given its program and a line or two to begin with: for Panos, commands that are typed at its prompt, for a program its directory and its command, and for Files the directory to show.

## What happens to what a box had

When a box ends, however that comes about, the kernel takes back:

| What | Becomes |
|---|---|
| Its memory | Free at once |
| Its windows | Gone, tiles too |
| The disc lock, if it had it | Free, and the other boxes are told that the disc may have changed |
| Its ends of pipes | Closed, so a reader gets to the end, and a writer hears that nobody is there |
| The note that it was playing | Silence |

What it wrote to a disc stays, of course. A change to `pfs:` that it was in the middle of never happened: [filing.md](filing.md) says how.

## Things that boxes share

Each of these is the kernel's, and a box only has the use of it.

- **The processor.** A box has it until the next hundredth of a second, or until it waits. Then the next that has something to do gets its turn. The box in front goes first when a key is pressed. The kernel itself is never interrupted while it works, so it needs no locks.
- **The screen.** A box draws in its own windows. The kernel puts them together, and only it knows where they are.
- **The keyboard** goes to the window in front, and the mouse to the one under the pointer. No program can take either.
- **The discs.** There is one lock for all of them, and a box takes it for each thing that it does with a file. The kernel also has a list of the files that are open, so that no other box changes them. Each Panos has a filing system of its own, in its own box. If another box has changed the disc since, it reads again what it knew. The blocks of `pfs:` are kept once, by the kernel.
- **Pipes**, by name.

## Two journeys

**You press a key.** The machine interrupts the processor, whatever box was going on. The kernel reads the key, and looks at which window is in front. A window of a program gets an event in its box's queue. For Panos the kernel puts the key's code in the queue in the shared page, as a PC's keyboard would send it, and interrupts the box. Panos then does what it would on a machine of its own. That box has the next turn.

**A program saves a file.** It calls Panos, in its own box, which is an ordinary call. Panos's File finds the disc, and its filing system asks the kernel for the lock. Then it asks for blocks to be read and written, checks nothing twice, and gives the lock back. For `pfs:` the kernel has only put the blocks in memory, and writes them a little later. If another box wants the lock meanwhile, it waits.

## Where the code is

| Folder | Has |
|---|---|
| `shared/` | `calls.h`: all that a box and the kernel agree on. Read this first |
| `kernel/` | `kernel.h` says what each file is for. `box.c` and `schedule.c` are the heart of what is on this page |
| `kernel/pc/`, `kernel/pi/` | What differs between machines |
| `box/` | What joins the port to the kernel, Files, and Paint, which is the command `pc:paint` |
| `filing/` | The filing system for `pfs:`. It runs in each box, and not in the kernel |
| `desk/`, `monitor/` | Programs with images of their own |
| `windows/` | The library for programs with windows |
| `../decompile/` | The port of Panos. It would run on a machine by itself, and has almost nothing that knows about Pantheon |

## Changing the desk

The desk is a program like any other. Two things are only for it: a window with no frame that is always seen (`WINDOW_IS_DOCK`), and bringing another program's window to the front (`CALL_DESK_SHOW`). So a quite different desk could be another image in its place, with no change to the rest. One with icons lying on the desk itself, or a menu bar, would need the kernel to have windows for those too.
