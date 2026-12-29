# Pantheon

A small operating system for a PC or a Raspberry Pi, which runs several copies of Panos at once, and other programs beside them. Each has a **box**: memory of its own, a picture, and a share of the processor. A box that goes wrong doesn't disturb the others.

It is an experiment. **It has only been run in QEMU**, as a PC, a Raspberry Pi 3 and a Pi Zero. The name is a place for all the gods.

![The dock, Panos, the file browser, and the paint program twice: in a window, and as a tile](docs/desk.png)

- **A kernel of its own**, with pre-emptive multitasking and protected memory.
- **Panos in each box**: the C port in `../decompile`, with its interpreter for programs in 32016 code. Acorn's own programs run unchanged.
- **A desktop**: a dock for starting programs, a browser for files, and windows that can be moved, stretched, or shrunk to a tile with a live picture of what is in them.
- **Programs with windows** can be [compiled in Panos itself](docs/panos-programs.md).
- **[A filing system of its own](docs/filing.md)**, which survives losing the power at any moment, and can repair itself.
- **Pipes**: `pipe:` joins a program in one box to a program in another.
- All the boxes use the same discs, safely.

**[docs/shape.md](docs/shape.md) explains how it is all organised**, and who owns what.

## Trying it

The port must be beside this folder, and be called `decompile`. It is https://github.com/drdpj/panos, and this was made with its commit `ba910ea`:

```
git clone https://github.com/drdpj/panos decompile
git clone https://github.com/drdpj/pantheon
cd pantheon
python build.py
try.cmd
```

`build.py` needs gcc for x86, and the port in `../decompile`. `try.cmd` makes a copy of Acorn's disc the first time, and one of a disc with examples, and uses those.

| With the mouse | Does |
|---|---|
| Click on a window | Brings it to the front, which gives it the keyboard |
| Drag its title | Moves it |
| Drag its corner, if there are lines in it | Changes its size |
| The line, the square and the red x | Make it a tile at the bottom of the screen, make it as large as it can be, and close it |
| Click on a tile | Brings that window back |
| Click on a program in the dock | Shows its window, or starts it. The right button always starts another |
| Double-click in Files | Opens a directory, runs a program in a new box, or opens a text in Acorn's Edit |

| Key | Does |
|---|---|
| F11 | Brings the window at the back to the front |
| Alt with 1 to 7 | Brings that box to the front |
| F12 | Gives Panos's picture the whole screen, or stops that |
| Alt+K | Stops the front box |
| Return | Starts it again, if it has stopped |

Type `help` for Acorn's programs, and `pc:help` for the others and the keys. `pc:format 2 yes` makes the empty third disc one of Pantheon's own, `pfs:`.

It begins with one box with Panos. There can be seven boxes besides the dock. The monitor and the paint program have nothing to do with Panos: one shows what each box is doing, and the other is for drawing with the mouse.

To see programs talk to each other, type this in one box with Panos. It waits:

```
pc:type pipe:news
```

Then in another:

```
cat adfs::0.$.PanosTests -output pipe:news
```

## On a Raspberry Pi

This is for a Pi 1, Zero, 2 or 3. It has the same boxes, windows and programs as on a PC, and the native compilers in a box make ARM or AArch64 code.

```
python build.py ../build/pantheon pi32 pi64
try_pi.cmd
```

That needs Clang, lld and llvm-objcopy. `try_pi.cmd` starts a Pi 3 in QEMU, and `try_pi.cmd zero` a Pi Zero.

**It has not been tried on a real Pi yet.** For that, get a card that starts Raspberry Pi OS, or put the Raspberry Pi's own `bootcode.bin`, `start.elf` and `fixup.dat` on a FAT32 card. Then copy what is in `../build/pantheon/card` to it, and Acorn's disc as `panos.dat`. That becomes `adfs:`, and the card itself is `host:`. An empty file `pantheon.pfs` of any size can be formatted for `pfs:`. The keyboard and the mouse must be plugged in at the start. If nothing is on the screen, the first serial port (pins 8 and 10, at 115,200 bits a second) may say why.

- One kernel is AArch64 code, for a Pi 3, and the other is 32-bit code for all of them.
- A Pi has no clock, so set the date with `set date`.
- The mouse can be any USB one: `kernel/pi/layout.c` reads what it says about itself.
- Slow devices behind a fast hub, as in a Pi 2 or 3, need a way of using USB that QEMU doesn't have. So that part of the port's `pi/usb_transfer.c` has never been run.

## How it works

| Folder | Has |
|---|---|
| `kernel/` | The kernel. `kernel.h` says what is in each file. `pc/` and `pi/` have what differs between the machines |
| `shared/calls.h` | All that a box and the kernel agree on: memory, interrupts, and 35 calls |
| `box/` | What joins the port to the kernel, in place of its `x86/` and `pi/` |
| `windows/` | What a program needs to have windows. [docs/windows.md](docs/windows.md) explains it |
| `panos/` | What a program that is compiled in Panos needs to have windows, and two examples |
| `pcc/`, [docs/pcc.md](docs/pcc.md) | Compiling C99 for Pantheon on another computer |
| `toolchain/` | An assembler and a linker for native programs, which also run in a box |
| `filing/`, [docs/filing.md](docs/filing.md) | The filing system for `pfs:` |
| `desk/`, `monitor/`, `paint/` | The dock, and two programs with windows |
| `tests/` | The tests: see below |

**Boxes.** A box thinks that it is a PC with only itself on it. The kernel interrupts it for the timer and for keys, as a PC would, and it goes on from there. So the port needed no changes. Pages of memory come when a box first touches them, so a Panos that isn't doing much has about 300 KB, though it could use 48 MB.

**Turns.** A box has the processor until the next hundredth of a second, or until it waits. The box in front goes first when a key is pressed. The kernel itself is never interrupted while it works.

**Discs.** Each Panos has a filing system of its own, which remembers parts of the disc. For each thing that it does with a file, it takes a lock. If another box has changed the disc since, it forgets what it remembered.

**Pipes.** A pipe holds 32 KB. A reader waits for more, and a writer waits for room. Once the writer has closed its end, the reader gets to the end of the file.

## What isn't here

- A modern C compiler that runs in a box. [docs/pcc.md](docs/pcc.md) has one that runs on another computer.
- Menus.
- In Files: copying a whole directory, or a file of more than about 14 MB.
- The Raspberry Pi 4 and 5. Their USB sockets and interrupts are different.
- pcc, and so C99 programs, on a Raspberry Pi. Acorn's C and Pascal compilers make native code there.
- The printer and `rs423:`. What is written to them is lost.
- **Files that are open in another box.** A box can delete a file that another is reading. The disc stays whole, but the other program gets an error.
- **Fair shares of the disc.** A program that took the lock and kept it would stop the others from using files. Panos never does that.
- `copy` can't write to a pipe with the name that it is given, as it takes `pipe:x` for a directory. Use `-output pipe:x`, which most of Acorn's programs have. The prompt's own commands, such as `.help`, don't.

## Tests

`sh tests/run.sh ../build/pantheon` runs them all at once, in about a minute. `run.sh ../build/pantheon pi64 pi32` runs the same ones as a Pi 3 and a Pi Zero. They type at the boxes in QEMU and read the screens. One of them, the rogue, makes calls with nonsense in them and tries what only a kernel may do, while the others must go on. `pcc_programs.sh` and `pcc.py` test pcc, and take another minute. `sh lint.sh` checks the code against the port's [STYLE.md](../decompile/STYLE.md).

## Licence

The new code is MIT, like the port's: see [LICENSE](LICENSE). [NOTICE.md](NOTICE.md) lists everything that is someone else's, with its version and licence.
