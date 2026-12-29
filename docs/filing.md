# Pantheon's own filing system

`pfs:` looks like Acorn's ADFS from Panos, with directories, dots between names, load and execution addresses, and locked files. Names can have 63 characters, though Panos itself only uses 15. Capitals are kept, and don't matter when a file is looked for.

It is made for two things: **the disc must be whole whenever the power goes**, and **a memory card must be written as little as possible**.

## Using it

| Command | Does |
|---|---|
| `pc:discs` | Shows the discs, with a number for each |
| `pc:format N` | Says what would be lost. `pc:format N yes` makes an empty disc |
| `pc:check N` | Reads everything, and says what is wrong. It changes nothing |
| `pc:repair N` | Puts right what can be, even if the disc can't be opened |
| `pc:sync` | Writes at once what is still in memory |

It can be on:

- a whole disc
- a part of a disc whose kind is `7F` in the table of parts. A disc of Acorn's or a FAT one can't be formatted by mistake
- a file `pantheon.pfs` in the main directory of the first FAT disc. That is the easy way for a Raspberry Pi's card: make a large file with that name, start Pantheon, and format disc 5

**What is written goes to the disc about two seconds after the last change, and after ten at most.** Until then the power can take the last changes, but never half of one. `pc:sync` before turning a machine off is a good habit.

## Why not something that there is already

littlefs (BSD, by Arm and others) was measured first, as it also survives losing its power. It is made for small flash chips. On a disc of 1 GB with 5,000 files:

| | littlefs 2.11.3 | This |
|---|---|---|
| The first save of 20 KB after the disc is opened | reads 24 MB | reads 92 KB |
| Changing 4 bytes at the start of 10 MB | writes 10 MB | writes 28 KB |

Each box opens the disc again whenever another has changed it, so the first of those would happen all the time. It has no repair either. None of its code is here, though the idea of never writing over what is in use is the same.

## How it works

The disc has blocks of 4 KB. **Nothing that is in use is ever written over.** A change puts new blocks in free places: the data, then the directory with the new entry, then the directory that that is in, and so on up to the root. Last comes the **summary**, one block that says where the root is. Until that is written, the disc is as it was.

| Block | Has |
|---|---|
| 0 | Nothing. It is left for whatever starts the computer |
| 1, 2 | Two summaries. The newer good one counts |
| 3 on | The map: a bit for each block. Each part of it has three places, as each summary may use another, and one must be free |
| The rest | Files, directories, and pointers to their blocks |

Every pointer has the **checksum** of the block that it leads to. So a block that has gone bad is noticed, and so is one that the disc never really wrote.

An entry in a directory has everything about a file. The names are in order with no gaps, so a file is found by halving. If a file or directory has more than one block, there are blocks of 508 pointers above it, in up to three levels.

**The kernel keeps the blocks in memory** for all the boxes: `kernel/cache.c`. It writes them later, in any order, but a summary only after everything else. What a program writes and then deletes never reaches the disc. Ten temporary files of 20 KB, each saved and deleted, cost six blocks in all.

A few blocks are kept back, so that a full disc always has room for deleting something. Deleting has to write a new directory before it can give anything back.

**The repair** makes the map again from what it finds. When a block can't be read, it looks through the disc for an older copy, and there often is one. If not, that part of a file becomes zeros, or some names are lost.

## What it can't do

- Keep more than one copy of everything. If a block with data goes bad, that data is lost.
- Know about a file that is open in another box.
- Be read by a PC without Pantheon. `filing/` is plain C that needs only the port's `disc/bytes.c`, so a program for that would be small.

## Tests

`tests/filing/` runs it on a disc in memory that writes in a random order and loses its power at any moment, even in the middle of a block. After that the disc must be whole, and have exactly what one of the last changes left. It also spoils blocks, or puts back what they had before, and repairs the disc. It is an ordinary program, for a computer with a C library:

```sh
sh tests/filing/build.sh /tmp/filing -fsanitize=address,undefined
/tmp/filing/filing_test 1 50     # the first seed, and how many sessions
```

More than 5,000 such power cuts have been tried in the present version. `tests/filing.py` uses it in boxes.
