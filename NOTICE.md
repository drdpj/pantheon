# What is ours, and what isn't

The [MIT licence](LICENSE) covers what was newly written for Pantheon. This is a list of everything else that is here, or that ends up in what is built from here.

**Whenever something is brought in, add it here in the same commit**: what it is, where it is from, the exact version, whose it is, and its licence, with a copy in `licences/`. `lint.sh` fails if anything in `pcc/versions.txt` is missing. Don't bring in anything that has the GPL, as this has the MIT licence.

| What | From | Version | Whose | Licence | Where it ends up |
|---|---|---|---|---|---|
| The port of Panos, and its drivers | [panos](https://github.com/drdpj/panos) | The one that [README.md](README.md) names | Daniel Jameson. Its design, and other things in it, are Acorn's | MIT, for what is ours. Its own [NOTICE.md](https://github.com/drdpj/panos/blob/main/NOTICE.md) has the rest | The kernel, and the Panos image |
| A hard disc with Panos 1.40, its compilers and its other programs | The port's `discs/panos-1.40.dat` | The port's | Acorn's work | Not covered by the MIT licence here | The discs that `build.py` makes, and the releases |
| Shapes of characters for MODEs 0 to 6, also used for the kernel's text | The ROM of the BBC Micro's MOS 1.20, in the port's `io/io_shapes.h` | The port's | Acorn, or whoever holds the rights now | None. We claim nothing in it | The kernel, the Panos image, and programs that use `windows/draw.c` |
| Shapes of characters for MODE 7 | RISC OS, in the same file | The port's | Copyright 1996 Acorn Computers Ltd | [Apache 2.0](licences/Apache-2.0.txt). Changed: the port's notice says how | The Panos image |
| pcc, a C compiler. `pcc/patches/` has pieces of it, with our changes | [pcc](https://github.com/rob-smallshire/pcc), Robert Smallshire's fork of [PortableCC](https://github.com/PortableCC/pcc) | `pcc/versions.txt` | Many people. They include Caldera International, whose terms ask that advertising mentions them | [Several, like BSD and ISC](licences/pcc.txt). Some scripts that configure it have the GPL, with an exception, and none of those is here | `cpp.rif` and `ccom.rif`, the compiler itself |
| panos-pcc-ns32k, the C library for pcc | [panos-pcc-ns32k](https://github.com/rob-smallshire/panos-pcc-ns32k) | `pcc/versions.txt` | Copyright 2026 Robert Smallshire | [BSD, 2 clauses](licences/panos-pcc-ns32k.txt) | Programs that pcc makes, and so all that `build.sh` makes for a box |
| Parts of that library's mathematical functions | FreeBSD's msun, and musl | The library's | Copyright 1993, 2004 Sun Microsystems; copyright 2005-2020 Rich Felker and others | [Sun's own, and MIT](licences/maths.txt) | The same, if they use those functions |
| panlink, a linker for 32016 programs | [panlink](https://github.com/rob-smallshire/panlink) | `pcc/versions.txt` | Copyright 2026 Robert Smallshire | [MIT](licences/panlink.txt) | `panlink.rif` |
| panasm, an assembler for them | [panasm](https://github.com/rob-smallshire/panasm) | `pcc/versions.txt` | Copyright 2026 Robert Smallshire | [MIT](licences/panasm.txt) | `panasm.rif` |

Only the patches for pcc are kept here. `pcc/build.sh` gets the rest from copies of those projects, and puts their licences beside what it builds.

A Raspberry Pi also needs its own `bootcode.bin`, `start.elf` and `fixup.dat` on the card. Those are Broadcom's and Raspberry Pi's, and [their licence](https://github.com/raspberrypi/firmware/blob/master/boot/LICENCE.broadcom) only allows them to be used on a Raspberry Pi. They aren't here.

`docs/pantheon-guide.pdf` has the letters that it uses of Palatino Linotype, Times New Roman and Lucida Console in it, which their owners allow for documents. The fonts themselves aren't here.

The code was written with help from an AI assistant (Claude).
