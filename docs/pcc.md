# pcc: modern C

Acorn's C compiler is from 1986, and knows only the C of that time. The [Portable C Compiler](https://github.com/PortableCC/pcc) knows C99, and much of C11. **It runs in a box, and makes native programs there.** It can also compile them on another computer. It is compiled by itself, and when it compiles itself again in a box, every byte is the same.

Nearly all of this is other people's work. pcc is Anders Magnusson's and others', and the version here is Robert Smallshire's [fork](https://github.com/rob-smallshire/pcc). The library is from his [panos-pcc-ns32k](https://github.com/rob-smallshire/panos-pcc-ns32k), which he wrote for the 32016. Here it is compiled for x86, with no change to its C.

## In a box

```
.swd host:$
pcc hello.c
hello
```

| Command | Makes |
|---|---|
| `pcc hello.c` | A program, `hello-rif` |
| `pcc hello.c +c` | An object, `hello-o` |
| `pcc hello.c +S` | Assembly language, `hello-s` |
| `pcc one.c two.o +o both.rif` | A program from several files, with another name |
| `pcc hello.c +DSIZE=3 +Ihost:$.part` | The same as `-D` and `-I` of other C compilers |

- **Names have a dot here**: `hello.c` is the file that Panos calls `hello-c`. Panos looks for options of its own in all that is typed, and takes the `-c` of `hello-c` for one. For the same reason options begin with `+`, though most work with `-` too.
- `#include "hello.h"` finds `hello-h`, in the directory where you are.
- A line at the prompt can have 255 characters.
- If a procedure is missing, the linker says nothing, as Panos may have it. The program names it when it is run.

It works on a PC, and on a Raspberry Pi with the 32-bit kernel: a Pi 1, Zero, 2 or 3. The 64-bit kernel has no pcc yet.

The command is there if one of the discs has a directory `pcc`, on `pfs:`, `host:` or `adfs:`. A box looks when it starts. `build.sh` below makes that directory: it is `../build/pcc/box` for a PC and `../build/pcc/box-arm` for a Pi. If they are there, `build.py` puts the first on a disc for `try.cmd`, `pcc.img`, and the second on the card for `try_pi.cmd zero`.

## Compiling on another computer

This needs Linux, or Ubuntu in Windows (WSL), with gcc, make, bison, flex and Python. Rob's repositories must be in `../tools`: `pcc`, `panos-pcc-ns32k`, `panasm` and `panlink`. Then, once:

```
sh pcc/build.sh ../build/pcc
```

And for each program, on Linux or Windows:

```
python pcc/pcc.py hello.c
```

That makes `hello.rif`, which is `hello` in Panos once it is on one of the discs. It can have windows, with `#include "window.h"`. The examples for Acorn's compiler, in `panos/`, can be compiled as they are. With `--arm` the program is for a Raspberry Pi.

## How it works

| Step | By |
|---|---|
| C to assembly language | pcc, with the changes in `pcc/patches/` |
| Assembly language to an object | `as86`, in `toolchain/`, or for a Pi `asarm` |
| Joining that with what is needed of the library | `link86`, in `toolchain/`. `decompile/native/object.h` describes the files |

Rob's library does its own `printf`, files, mathematics and so on. Underneath it needs little: `open`, `read`, `write`, `lseek`, `close`, `malloc` and a few more. A program finds those in Panos by name when it starts, as programs from Acorn's compiler find theirs. `pcc/library/` has what had to be different here, such as `setjmp`.

## How a Raspberry Pi gets its code

pcc has a part for ARM, but it can't be used: only 8 of 40 test programs compiled at all, and those were often wrong. So **pcc always writes what an x86 would do, and `asarm` turns that into ARM code.** pcc uses only about 80 different instructions of x86, so that is a small program, and what was tested on x86 stays right.

- **Each register of x86 has its own place** among ARM's 16. Three of the others are free for use within one instruction.
- **The stack looks as on x86.** So the arguments are where native programs for ARM have them.
- **The flags are followed.** After a subtraction, ARM's carry means the opposite of x86's. `asarm` remembers what set the flags, and chooses the right condition, or turns the carry over.
- **The x87's stack** goes in fixed registers, as its depth is known at every instruction.
- It is code for ARMv6 with VFPv2, so every Pi can run it. That has no division, so an object that divides gets a small procedure for it.

The programs are about a quarter larger than on x86. How fast they are hasn't been measured, as they have only been run in QEMU.

`tests/compare_arm.py` compares random programs with GCC's, as `compare.py` does for x86. It puts them all in one image that runs on a bare ARM1176 in QEMU, the processor of a Pi Zero. More than 1,300 different ones gave the same results. All 4,516 numbers of the library's test of its mathematical functions are right to the last bit, which the x87 can't do. And pcc compiles itself on a Pi Zero in QEMU, with the same result as on another computer.

## Its parts, in a box

`pcc` runs `cpp`, `ccom`, `as86` and `link86`, one after another. `build.sh` makes those from pcc and `toolchain/`, and two more. They can be used by themselves, such as `pcc:as86`:

| Program | Does |
|---|---|
| `as86 hello-s` | Assembles what pcc wrote for x86, to `hello-o` |
| `link86 -o hello-rif hello-o pcc-lib` | Links a native program. With `-names` it lists what the program wants from Panos |
| `link86 -library -o my-lib one-o two-o` | Makes a library |
| `panasm`, `panlink` | Rob's assembler and linker for **32016** programs, as native code. His own documentation describes them |

as86 knows the 100 or so instructions that pcc writes, and no more. `tests/assembler.py` compares it with GNU's assembler: every byte is the same. `tests/toolchain.py` has as86 and link86 make themselves in a box, and the result is the same as when they are made on another computer. It also has panasm and panlink make a 32016 program there, and that is the same as from Acorn's linker.

## Staying in step with Rob

pcc, its library, panasm and panlink are all his, and he improves them often. So:

1. **`pcc/versions.txt` says which version of each we use.** `build.sh` uses those, whatever is checked out in `../tools`.
2. **Before any work on pcc or its library, and before each release, run `python pcc/sync.py`.** It lists what is new.
3. **Take it with `python pcc/sync.py --take`.** That builds, compares random programs with GCC, and runs the tests in Pantheon. If anything fails, it goes back to the versions from before.
4. **His files are never changed here.** What must be different for x86 is in `pcc/library/`, `pcc/include/` or `pcc/patches/`. If a patch doesn't fit any more, see whether he or pcc's authors have fixed the same thing. Then it can go.
5. **What would help him goes back to him**, as an issue.

## What was wrong

`tests/compare.py` compiles random programs with pcc and with GCC, and compares what they do. At first about 1 in 10 was wrong. These were the reasons. None of them comes from the work on the 32016, and `pcc/patches/` has a change for each:

| Fault | In |
|---|---|
| A variable that was moved to memory, to make room, was read from a wrong address | The part for every processor |
| `(unsigned)(v / 128)` was wrong if `v` was less than 0 | i386 |
| Each call of a function that returns a structure took 4 bytes too many from the stack | i386 |
| `p(d(1), d(2))`, with functions that return `double`, had its arguments the wrong way round | i386 |
| `(g & 7) * (v / w)` with 64-bit numbers: the wrong side was found first, and there were no registers left for the other. The compiler stopped, or never ended | i386 |
| Where an instruction needs a certain register, such as `CL` for a shift, what was in it could be written over too soon | The part for every processor |
| `(a == b) != 1` and `(a != b) == 0` meant the opposite | The part for every processor |
| `-32768 / 6u` divided a much larger number | The part for every processor |
| `(v << 0) / u`, with an unsigned `u`, was a division with a sign | The part for every processor |
| Without its debugging (`PCC_DEBUG`), the compiler didn't know which registers it may not use, and made other code | The part for every processor |
| A `main` that ended without `return` gave a random result. In C99 it is 0 | The part for every processor |

With all of them, 3,500 new random programs did what GCC's do, each compiled in three ways. That is a good sign, but no proof: random programs have hardly any floating point, pointers or structures in them.

GCC is told that an `int` that overflows wraps round, and pcc doesn't promise that. So a program that depends on it can differ, such as `random-c.py 401706`.

These are reported to pcc's authors, as [66](https://github.com/PortableCC/pcc/issues/66) to [73](https://github.com/PortableCC/pcc/issues/73), and to [Robert](https://github.com/rob-smallshire/pcc/issues/1). The last two in the table aren't reported yet. A version of pcc that has one of the changes doesn't need its patch.

## Not right, or not here

- A NaN that is worked out while compiling, such as `INF - INF`, becomes 0.
- On ARM, dividing by 0 gives some number, and not an error.
- On x86, the x87 keeps more digits than a `double` has until a number is stored. So the last digit of a result can be different, and what is too large for a `double` may not be infinity at once.
- `printf` has no `%a`.
- `__attribute__((weak))` and constructors, which as86 refuses.
- `char` has no sign, as in Acorn's compiler.

## What is next

**AArch64**, for the 64-bit kernel. pcc's own part for it is no better than the one for ARM. A large [change](https://github.com/PortableCC/pcc/pull/47) by somebody else is waiting to be looked at there.
