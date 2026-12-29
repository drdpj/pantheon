"""Compare what pcc with asarm, and GCC, make of the same C programs.

usage: compare_arm.py TOOLS RANDOM_C [COUNT [FIRST]]

This is compare.py for 32-bit ARM. pcc and asarm make a program for ARM, and GCC one for x86, which has the same types.
The programs for ARM all go in one image, which runs in QEMU as the processor of a Pi Zero with nothing else: arm/start.S.
It needs arm-none-eabi-as and ld. QEMU_ARM says where qemu-system-arm is.
"""

import concurrent.futures
import os
import pathlib
import re
import struct
import subprocess
import sys
import tempfile

import compare
from compare import GCC, SYSTEM, WAYS, generator, outcome, run, tools

HERE = pathlib.Path(__file__).resolve().parent
QEMU = os.environ.get('QEMU_ARM', '/mnt/c/Program Files/qemu/qemu-system-arm.exe')
TARGET = [
    '-cpu',
    'arm1176',
    '-M',
    'versatilepb',
    '-m',
    '128',
    '-display',
    'none',
    '-serial',
    'null',
]
FIRST_PLACE = 0x100000  # of a program in memory
CALL_ARM, WORD = 2, 0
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
        [tools / 'asarm', f'{stem}.s', '-o', f'{stem}.o'],
    ):
        done = run(command)
        if done.returncode:
            return 'failed: ' + (done.stdout + done.stderr).decode()[:200]
    return pathlib.Path(f'{stem}.o')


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
        base = FIRST_PLACE + len(self.bytes)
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
            if kind == CALL_ARM:
                word |= ((to - (base + where + 8)) >> 2) & 0xFFFFFF
            else:
                assert kind == WORD
                word = (word + to) & 0xFFFFFFFF
            memory[where : where + 4] = word.to_bytes(4, 'little')
        mains = [s for s in symbols if names[s[0] : names.index(b'\0', s[0])] == b'main']
        self.mains.append(place(mains[0]))
        self.bytes += memory

    def write(self, start, output):
        """Link what starts the programs, and put them after it."""
        folder = output.parent
        (folder / 'programs').write_bytes(self.bytes)
        words = ', '.join(map(str, [len(self.mains), *self.mains]))
        (folder / 'table.S').write_text(
            f'.data\n.globl table\n.align 2\ntable: .word {words}\n'
            f'.section .programs, "ax"\n.incbin "{folder / "programs"}"\n'
        )
        run(['arm-none-eabi-as', '-o', folder / 'table.o', folder / 'table.S'])
        link_start(output, start, folder / 'table.o')


def link_start(output, *objects):
    places = ['-Ttext=0x10000', f'--section-start=.programs={FIRST_PLACE:#x}']
    linked = run(['arm-none-eabi-ld', *places, '-o', output, *objects])
    if linked.returncode:
        sys.exit(linked.stderr.decode())


def run_image(image):
    """Return what each program wrote, and its result."""
    name = str(image)
    if QEMU.endswith('.exe'):
        name = run(['wslpath', '-w', image]).stdout.decode().strip()
    command = [QEMU, *TARGET, '-semihosting-config', 'enable=on,target=native', '-kernel', name]
    try:
        done = subprocess.run(command, capture_output=True, timeout=100, check=False)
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
        start = work / 'start.o'
        built = run(
            [
                'arm-none-eabi-as',
                '-mcpu=arm1176jzf-s',
                '-mfpu=vfpv2',
                '-o',
                start,
                HERE / 'arm/start.S',
            ]
        )
        if built.returncode:
            sys.exit(built.stderr.decode())
        (work / 'none.S').write_text('.data\n.globl table\ntable: .word 0\n')
        run(['arm-none-eabi-as', '-o', work / 'none.o', work / 'none.S'])
        link_start(work / 'none', start, work / 'none.o')
        symbols = run(['arm-none-eabi-nm', work / 'none']).stdout.decode()
        image = Image(int(re.search(r'(\w+) \w putchar', symbols)[1], 16))
        found, expected = [], []
        for want, programs in ready:
            for title, program in programs:
                if isinstance(program, str):
                    found.append(f'{title}: {program}')
                else:
                    image.add(program)
                    expected.append((title, want))
        image.write(start, work / 'image')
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
