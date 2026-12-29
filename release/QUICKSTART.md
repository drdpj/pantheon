# Quick start

Pantheon runs several copies of Panos at once, and other programs beside them, each in a box of its own. Panos is the operating system that Acorn made for the 32016 second processor of the BBC Micro.

**It is an experiment, and it has only been run in QEMU.** Get a zip file from the [releases](https://github.com/drdpj/pantheon/releases) and unpack it. The book is `pantheon-guide.pdf`.

## In an emulator, on any computer

1. Get [QEMU](https://www.qemu.org/download/). On Debian or Ubuntu: `sudo apt install qemu-system-x86`. On a Mac: `brew install qemu`.
2. Unpack `pantheon-pc.zip`.
3. Run `start.cmd` on Windows, or `sh start.sh` on anything else.

Click on the window, and QEMU takes the mouse. Ctrl-Alt-G gives it back.

## On a Raspberry Pi

It is for the Pi 1, Zero, 2 and 3. It isn't for the Pi 4 or 5, whose chips are different. **Nobody has tried it on a real Pi yet.** Please say in an [issue](https://github.com/drdpj/pantheon/issues) how it goes.

1. Format a memory card as FAT32. This removes what is on it.
2. Get `bootcode.bin`, `start.elf` and `fixup.dat` from [Raspberry Pi's firmware](https://github.com/raspberrypi/firmware/tree/master/boot), and put them on the card. They start every Pi, and are Raspberry Pi's own, so they aren't in the zip file.
3. Unpack `pantheon-raspberry-pi.zip`. Put all that is in its folder on the card, but not the folder itself.
4. Plug in a screen, a USB keyboard and a mouse, then the card, and then the power.

A Pi doesn't know the date. Set it with `set date 24-dec-2026 12:00`.

## First things to try

Panos shows `->` when it is ready. The dock on the right starts more programs.

| Type | What it does |
|---|---|
| `help` | Lists Acorn's programs |
| `pc:help` | Lists the others, and the keys |
| `cat` | Lists the files in this directory |
| `adfs::0.$.PanosDemos.fourier` | Draws curves |
| `.swd host:$` and then `pcc hello.c` | Compiles a C99 program. `hello` then runs it |
| `pc:discs` | Lists the discs, with their numbers |

One disc is empty. On a PC `pc:format 2 yes` makes it one of Pantheon's own, `pfs:`, which survives losing the power. On a Pi it is a file on the card, and `pc:discs` says its number.

## Whose it is

What was written for Pantheon has the MIT licence. **Panos, its programs and the disc `panos.dat` are Acorn's work, and not covered by it.** The C compiler is by many people, with licences of their own. `NOTICE.md` has the whole list.
