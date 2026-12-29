# pcc: modern C

Acorn's C compiler is from 1986, and knows only the C of that time. The [Portable C Compiler](https://github.com/PortableCC/pcc) knows C99, and much of C11. **It can compile programs for Pantheon now, on another computer.** It doesn't run in Pantheon itself yet.

Nearly all of this is other people's work. pcc is Anders Magnusson's and others', and the version here is Robert Smallshire's [fork](https://github.com/rob-smallshire/pcc). The library is from his [panos-pcc-ns32k](https://github.com/rob-smallshire/panos-pcc-ns32k), which he wrote for the 32016. Here it is compiled for x86, with no change to its C.

## Compiling a program

This needs Linux, or Ubuntu in Windows (WSL), with gcc, make, bison, flex and Python. Rob's two repositories must be in `../tools`. Then, once:

```
sh pcc/build.sh ../build/pcc
```

And for each program, on Linux or Windows:

```
python pcc/pcc.py hello.c
```

That makes `hello.rif`, which is `hello` in Panos once it is on one of the discs. It can have windows, with `#include "window.h"`. The examples for Acorn's compiler, in `panos/`, can be compiled as they are.

## How it works

| Step | By |
|---|---|
| C to assembly language | pcc, with the changes in `pcc/patches/` |
| Assembly language to an ELF object | GNU's assembler |
| Joining that with the library | GNU's linker |
| ELF to a native program | `pcc/elf.py`. `decompile/native/object.h` describes these |

Rob's library does its own `printf`, files, mathematics and so on. Underneath it needs little: `open`, `read`, `write`, `lseek`, `close`, `malloc` and a few more. A program finds those in Panos by name when it starts, as programs from Acorn's compiler find theirs. `pcc/library/` has what had to be different here, such as `setjmp`.

## What was wrong

`tests/compare.py` compiles random programs with pcc and with GCC, and compares what they do. At first about 1 in 10 was wrong. These were the reasons. None of them comes from the work on the 32016, and `pcc/patches/` has a change for each:

| Fault | In |
|---|---|
| A variable that was moved to memory, to make room, was read from a wrong address | The part for every processor |
| `(unsigned)(v / 128)` was wrong if `v` was less than 0 | i386 |
| Each call of a function that returns a structure took 4 bytes too many from the stack | i386 |
| `p(d(1), d(2))`, with functions that return `double`, had its arguments the wrong way round | i386 |
| 64-bit arithmetic, or a shift by the result of a division, could run out of registers. The compiler stopped, never ended, or made wrong code | i386 |

About 2 in 1,700 were still wrong after that, all with 64-bit numbers. So **don't trust it with anything important yet**.

## Not right, or not here

- Those two in 1,700: `random-c.py 5333 longs` and `random-c.py 9389 longs`.
- A NaN that is worked out while compiling, such as `INF - INF`, becomes 0.
- The x87 keeps more digits than a `double` has until a number is stored. So the last digit of a result can be different, and what is too large for a `double` may not be infinity at once.
- `printf` has no `%a`.
- `char` has no sign, as in Acorn's compiler.

## What is next

1. **An x86 assembler that runs in a box**, for what pcc writes and no more.
2. **pcc itself in a box**, compiled by itself.
3. **ARM and AArch64**, for the Raspberry Pi. pcc has both, but nobody here has tried them, and the same comparison must be done first.
