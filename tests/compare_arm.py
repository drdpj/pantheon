"""Compare what pcc with asarm or asa64, and GCC, make of the same C programs.

usage: compare_arm.py TOOLS RANDOM_C [COUNT [FIRST]]

This is compare.py for ARM. pcc and asarm make a program for ARM, and GCC one for x86, which has the same types.
The programs for ARM all go in one image, which runs in QEMU as the processor of a Pi Zero with nothing else: arm/start.S.
It needs arm-none-eabi-as and ld. With MACHINE=a64 in the environment it does the same for AArch64, with asa64 and
a64/start.S, and needs clang and ld.lld. QEMU_ARM, CLANG and LLD say where those programs are, if they are elsewhere. They
can be ones for Windows, as they only get names in the folder that they run in.
"""

import concurrent.futures
import dataclasses
import os
import pathlib
import re
import shutil
import struct
import subprocess
import sys
import tempfile

import compare
from compare import GCC, SYSTEM, WAYS, generator, outcome, run, tools

HERE = pathlib.Path(__file__).resolve().parent
QEMU = '/mnt/c/Program Files/qemu/qemu-system-'
WORD, CALL_ARM, CALL_A64, WORD_A64 = 0, 2, 3, 4  # kinds of change in an object file


@dataclasses.dataclass
class Machine:
    """What is different between the two processors."""

    assembler: str  # ours
    assemble: list  # what makes an object file of start.S
    link: list
    start: str
    text: int  # where start.S goes in memory
    programs: int  # and all the programs, after it
    emulator: list


MACHINES = {
    'arm': Machine(
        assembler='asarm',
        assemble=['arm-none-eabi-as', '-mcpu=arm1176jzf-s', '-mfpu=vfpv2'],
        link=['arm-none-eabi-ld'],
        start='arm/start.S',
        text=0x10000,
        programs=0x100000,
        emulator=[
            os.environ.get('QEMU_ARM', QEMU + 'arm.exe'),
            '-M',
            'versatilepb',
            '-cpu',
            'arm1176',
        ],
    ),
    'a64': Machine(
        assembler='asa64',
        assemble=[os.environ.get('CLANG', 'clang'), '--target=aarch64-none-elf', '-c'],
        link=[os.environ.get('LLD', 'ld.lld')],
        start='a64/start.S',
        text=0x40080000,
        programs=0x41000000,
        emulator=[
            os.environ.get('QEMU_ARM', QEMU + 'aarch64.exe'),
            '-M',
            'virt',
            '-cpu',
            'cortex-a53',
        ],
    ),
}
machine = MACHINES[os.environ.get('MACHINE', 'arm')]
# ARM has true doubles, and the x87 more precision than that.
DOUBLES = ['-msse2', '-mfpmath=sse']
CODE, DATA, ZERO = 1, 2, 3
# What the programs want beside putchar. pcc makes this too.
HELP = r"""
void *memcpy(void *t, const void *f, unsigned n) { char *a = t; const char *b = f; while (n--) *a++ = *b++; return t; }
void *memset(void *t, int c, unsigned n) { char *a = t; while (n--) *a++ = c; return t; }
"""


def make(source, folder, includes, way, stem):
    """Compile with pcc for ARM. Return the object file, or what was wrong."""
    stem = folder / stem
    names = ['-D__i386__=1', '-D__PCC__=1', *includes]
    for command in (
        [tools / 'cpp', *names, '-S', tools / 'include', source, f'{stem}.i'],
        [tools / 'ccom', *way.split(), f'{stem}.i', f'{stem}.s'],
        [tools / machine.assembler, f'{stem}.s', '-o', f'{stem}.o'],
    ):
        done = run(command)
        if done.returncode:
            return 'failed: ' + (done.stdout + done.stderr).decode()[:200]
    return pathlib.Path(f'{stem}.o')


def change_pair(memory, where, to):
    """Add an address to the number in two instructions, which have 16 bits each."""
    pair = struct.unpack_from('<2I', memory, where)
    number = (pair[0] >> 5 & 0xFFFF) + ((pair[1] >> 5 & 0xFFFF) << 16) + to
    halves = [number & 0xFFFF, number >> 16 & 0xFFFF]
    changed = [p & ~(0xFFFF << 5) | h << 5 for p, h in zip(pair, halves, strict=True)]
    struct.pack_into('<2I', memory, where, *changed)


class Image:
    """All the programs, each at its own place, with their addresses filled in."""

    def __init__(self, putchar):
        self.putchar = putchar
        self.bytes = bytearray()
        self.mains = []

    def add(self, program):
        contents = program.read_bytes()
        header = struct.unpack_from('<9I', contents)
        code, data, zeros, symbol_count, change_count = header[3:8]
        at = 36 + code + data
        symbols = [struct.unpack_from('<3I', contents, at + 12 * i) for i in range(symbol_count)]
        at += 12 * symbol_count
        changes = [struct.unpack_from('<4I', contents, at + 16 * i) for i in range(change_count)]
        names = contents[at + 16 * change_count :]
        base = machine.programs + len(self.bytes)
        starts = {CODE: base, DATA: base + code, ZERO: base + code + data}
        memory = bytearray(contents[36 : 36 + code + data] + bytes(zeros + 16))
        memory += bytes(-len(memory) % 16)

        def place(symbol):
            name = names[symbol[0] : names.index(b'\0', symbol[0])].decode()
            if symbol[1]:
                return starts[symbol[1]] + symbol[2]
            assert name == 'putchar', f'{program} wants {name}'
            return self.putchar

        for section, offset, symbol, kind in changes:
            where = starts[section] - base + offset
            word = int.from_bytes(memory[where : where + 4], 'little')
            to = place(symbols[symbol])
            if kind == WORD_A64:
                change_pair(memory, where, to)
                continue
            if kind == CALL_ARM:
                word |= ((to - (base + where + 8)) >> 2) & 0xFFFFFF
            elif kind == CALL_A64:
                word |= ((to - (base + where)) >> 2) & 0x3FFFFFF
            else:
                assert kind == WORD
                word = (word + to) & 0xFFFFFFFF
            memory[where : where + 4] = word.to_bytes(4, 'little')
        mains = [s for s in symbols if names[s[0] : names.index(b'\0', s[0])] == b'main']
        self.mains.append(place(mains[0]))
        self.bytes += memory

    def write(self, folder):
        """Link what starts the programs, and put them after it."""
        (folder / 'programs').write_bytes(self.bytes)
        words = ', '.join(map(str, [len(self.mains), *self.mains]))
        (folder / 'table.S').write_text(
            f'.data\n.globl table\n.balign 4\ntable: .word {words}\n'
            '.section .programs, "ax"\n.incbin "programs"\n'
        )
        link_start(folder, 'image', 'table')


def assemble(folder, name):
    done = run([*machine.assemble, '-o', f'{name}.o', f'{name}.S'], cwd=folder)
    if done.returncode:
        sys.exit(done.stderr.decode())


def link_start(folder, output, table):
    """Link start.S with the table of programs."""
    assemble(folder, table)
    places = [f'-Ttext={machine.text:#x}', f'--section-start=.programs={machine.programs:#x}']
    done = run([*machine.link, *places, '-o', output, 'start.o', f'{table}.o'], cwd=folder)
    if done.returncode:
        sys.exit(done.stderr.decode())


def run_image(image):
    """Return what each program wrote, and its result."""
    command = [
        *machine.emulator,
        *'-m 128 -display none -serial null -semihosting-config enable=on,target=native'.split(),
        '-kernel',
        image.name,
    ]
    try:
        done = subprocess.run(
            command, cwd=image.parent, capture_output=True, timeout=100, check=False
        )
        written = done.stdout + done.stderr
    except subprocess.TimeoutExpired as slow:
        written = (slow.stdout or b'') + (slow.stderr or b'')
    written = written.replace(b'\r\n', b'\n')
    results = []
    for part in written.split(b'\n@begin\n')[1:]:
        text, _, end = part.partition(b'\n@')
        found = re.search(rb'result ([0-9a-f]{8})', end)
        trouble = end.partition(b'\n')[0].decode() if not end.startswith(b'result') else None
        results.append((text, int(found[1], 16) & 0xFF if found else None, trouble))
    return results


def prepare(work, source, helpers):
    """Return what GCC's program does, and pcc's programs, or None if GCC can't make it."""
    folder = pathlib.Path(tempfile.mkdtemp(dir=work))
    includes = [f'-I{work}', f'-I{generator.parent / "pandora"}']
    built = run(['gcc', '-O1', *GCC, *DOUBLES, *includes, '-c', '-o', folder / 'gcc.o', source])
    if built.returncode:
        return None
    want = outcome([folder / 'gcc.o'], folder, 'by-gcc')
    if not isinstance(want, tuple) or not want[0]:
        return None
    programs = []
    for number, way in enumerate(WAYS):
        made = make(source, folder, includes, way, f'pcc{number}')
        if isinstance(made, pathlib.Path):
            program = folder / f'program{number}'
            linked = run([tools / 'link86', '-o', program, made, *helpers])
            made = program if linked.returncode == 0 else 'link: ' + linked.stderr.decode()
        programs.append((f'{source.name} with {way}', made))
    return want, programs


def main():
    # On this computer's own disc, as there are many files.
    with tempfile.TemporaryDirectory() as name:
        work = pathlib.Path(name)
        (work / 'system.c').write_text(SYSTEM)
        (work / 'help.c').write_text(HELP)
        (work / 'stdio.h').write_text('int putchar(int);\n')
        library = generator.parent.parent / 'lib'
        for number, part in enumerate(
            [work / 'system.c', library / 'longlong.c', library / 'longflt.c']
        ):
            run(['gcc', '-O1', *GCC, '-c', '-o', work / f'system{number}.o', part])
        parts = [work / 'help.c', library / 'longlong.c', library / 'longflt.c']
        helpers = [make(p, work, [], WAYS[0], f'help{i}') for i, p in enumerate(parts)]
        wrong = [h for h in helpers if isinstance(h, str)]
        if wrong:
            sys.exit(wrong[0])
        run([tools / 'link86', '-library', '-o', work / 'help.lib', *helpers])
        sources = [HERE / 'c/reals.c', *compare.find_sources(work)]
        with concurrent.futures.ThreadPoolExecutor(10) as pool:
            ready = pool.map(lambda s: prepare(work, s, [work / 'help.lib']), sources)
            ready = [r for r in ready if r is not None]
        shutil.copy(HERE / machine.start, work / 'start.S')
        assemble(work, 'start')
        (work / 'none.S').write_text('.data\n.globl table\ntable: .word 0\n')
        link_start(work, 'none', 'none')
        symbols = run(['readelf', '-sW', work / 'none']).stdout.decode()
        image = Image(int(re.search(r'(\w+) .* putchar\n', symbols)[1], 16))
        found, expected = [], []
        for want, programs in ready:
            for title, program in programs:
                if isinstance(program, str):
                    found.append(f'{title}: {program}')
                else:
                    image.add(program)
                    expected.append((title, want))
        image.write(work)
        results = run_image(work / 'image')
        for (title, want), got in zip(expected, results, strict=False):
            if got != (want[0], want[1] & 0xFF, None):
                found.append(f'{title}: {got[2] or "DIFFERS"}')
        if len(results) != len(expected):
            found.append(f'{expected[len(results) - 1][0]}: it never ends')
        for f in found:
            print(f)
        print(f'{len(ready)} of {len(sources)} programs compared, {len(found)} differences')
        sys.exit(bool(found) or len(ready) < 0.9 * len(sources))


if __name__ == '__main__':
    main()
