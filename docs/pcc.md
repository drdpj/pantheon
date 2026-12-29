# A plan for pcc

Acorn's C compiler is from 1986. It knows only the C of that time, and still runs in the 32016 interpreter. The [Portable C Compiler](https://github.com/PortableCC/pcc) knows C99 and much of C11. **Nothing here has been done yet.** This is from reading the source on 28 December 2026.

## What there is already

Rob Smallshire has a [fork](https://github.com/rob-smallshire/pcc) with a back end for the 32016, and [a project](https://github.com/rob-smallshire/panos-pcc-ns32k) around it with a library, an assembler and tests. It runs on Panos itself, and also as a cross-compiler. So these are done:

- pcc knows about Panos (`os/panos`), and its driver and files work there.
- Faults in the common parts of pcc have been found and fixed.
- There is a C library for it, written in C, with its headers.
- There are tests to compare with.

The same source has back ends for i386, ARM and AArch64, which are what we need for the PC and the Raspberry Pi. We haven't tried any of them.

pcc's own licences are BSD ones, and so is Rob's project. Both can be used beside our MIT code, if their notices are kept.

## What is missing

pcc writes assembly language, as text. Our linker wants object files of its own kind (`decompile/native/object.h`). For the 32016, Rob has an assembler for that step. For x86 and ARM we need something.

| Way | For | Against |
|---|---|---|
| **An assembler of our own**, for what pcc writes and no more | Works inside Panos, with nothing else | One for each processor. x86 first |
| **GNU's assembler, and a converter** from its object files to ours | Little work | Only on a modern computer |

## In what order

1. **Cross-compile for x86 on a modern computer.** Build pcc for i386, use GNU's assembler, and convert. This shows whether pcc's code and our loader and library fit together. `hello` and `clock` should work with no changes.
2. **A library for modern C.** Either Rob's, compiled for x86, or headers with prototypes for what `decompile/native/` has already.
3. **An x86 assembler** that runs in a box.
4. **pcc itself in a box**, as a native program, made by step 1. It needs more of the C library than there is now, such as `open` and `read`.
5. **Cross-compiling from a box.** One pcc is for one processor, so there will be a program for each: x86, ARM, AArch64 and the 32016. The last is Rob's as it is.

Acorn's compiler stays for old source and for Pascal, which pcc doesn't have.

## Not known

- How good the i386, ARM and AArch64 back ends are. Rob's work was on the 32016.
- Whether pcc's code is faster than ours. Both should be measured with the same programs.
- What Rob would like to do with this. Fixes to the common parts should go to his fork, or to pcc.
