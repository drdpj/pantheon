"""Build Pantheon: the kernel, and the programs that its boxes run.

usage: build.py [OUTPUT_FOLDER [MACHINE...]]     the folder is ../build/pantheon if it isn't given

A machine is one of these, and all of them are built if none is given:
  pc    needs gcc and ld for x86, as MinGW or Linux has them. usual/pantheon.bin is for QEMU's -kernel or GRUB
  pi64  for a Raspberry Pi 3
  pi32  for a Raspberry Pi Zero, 1, 2 or 3
Those for the Pi need Clang and its linker, and are in folders with these names. CLANG, LLD and OBJCOPY can say where the
programs are. If both have been built, the folder "card" has what goes on a Pi's memory card.

Much of the C is the port's, in ../decompile. In each folder rogue/ has another kernel for the tests, with tests/rogue in
place of the monitor.
"""

import concurrent.futures
import dataclasses
import os
import pathlib
import shutil
import subprocess
import sys

HERE = pathlib.Path(__file__).resolve().parent
PORT = HERE.parent / 'decompile'
sys.path.insert(0, str(PORT))
sys.path.insert(0, str(PORT / 'tests/disc'))
import blank
import compile as compiler

WARNINGS = '-std=c11 -O2 -Wall -Wextra -Wshadow -Wconversion -Werror'
ALONE = (
    '-ffreestanding -fno-builtin -fno-stack-protector -fno-pic -fno-asynchronous-unwind-tables '
    '-fno-omit-frame-pointer -fno-optimize-sibling-calls'
)
AT_ONCE = 8


@dataclasses.dataclass
class Machine:
    name: str
    compiler: str
    target: str  # flags for the processor
    integers: str  # and for all files but those that use real numbers
    native: str  # how the names of the port's files begin that make native code for it
    kernel: str  # the folder in kernel/
    drivers: tuple  # the port's, for the kernel
    exceptions: str  # the port's file for a box
    port_start: tuple = ()  # assembler that the port has for this processor
    boot: str = 'boot.S'
    load_address: int = 0
    kernel_base: int = 0xC0000000


CLANG = os.environ.get('CLANG', 'clang')
PI_DRIVERS = ('card', 'mailbox', 'pins', 'serial', 'sound', 'timer')
PI_DRIVERS += ('usb', 'usb_device', 'usb_transfer')
MACHINES = {
    'pc': Machine(
        name='pc',
        compiler='gcc',
        target='-m32 -march=i686 -fno-leading-underscore',
        integers='-mno-sse',
        native='x86_',
        kernel='pc',
        drivers=tuple(f'x86/{n}.c' for n in ('ata', 'date', 'serial', 'sound')),
        exceptions='x86/exceptions.c',
    ),
    'pi64': Machine(
        name='pi64',
        compiler=CLANG,
        target='--target=aarch64-none-elf -mcpu=cortex-a53',
        integers='-mgeneral-regs-only',
        native='a64_',
        kernel='pi',
        drivers=tuple(f'pi/{n}.c' for n in PI_DRIVERS),
        exceptions='pi/exceptions.c',
        port_start=('pi/support64.S',),
        boot='boot64.S',
        load_address=0x80000,
        kernel_base=0xFFFFFFFFC0000000,
    ),
    # The first Pi's processor can't do more than this, and the later ones can do all of it.
    'pi32': Machine(
        name='pi32',
        compiler=CLANG,
        target='--target=arm-none-eabi -mcpu=arm1176jzf-s -marm',
        integers='-mfloat-abi=soft',
        native='arm_',
        kernel='pi',
        drivers=tuple(f'pi/{n}.c' for n in PI_DRIVERS),
        exceptions='pi/exceptions.c',
        port_start=('pi/support32.S',),
        boot='boot32.S',
        load_address=0x8000,
    ),
}
REAL_FLAGS = {'pi32': '-mfpu=vfpv2 -mfloat-abi=softfp'}

# The port's files that aren't for a box. The first two have others in their place.
NOT_FOR_BOX = ('system.c', 'discs.c')
NATIVE = ('x86_', 'arm_', 'a64_')
PORT_FOLDERS = ('panos', 'cpu', 'programs', 'io', 'disc', 'native', 'system')

# box/ has procedures of its own with these names, some of which use the port's.
RENAMED = {'library.c': 'library_find', 'load.c': 'native_run'}


def run(program, *arguments):
    # Windows doesn't find "ld.lld" by itself, as that seems to have an extension already.
    found = shutil.which(program) or program
    subprocess.run([found, *map(str, arguments)], check=True)


class Builder:
    """Builds for one machine, in a folder of its own."""

    def __init__(self, machine, output):
        self.machine, self.output = machine, output
        self.is_pc = machine.kernel == 'pc'

    def compile_all(self, folder, sources, flags=(), uses_reals=False):
        """Compile C files, but only those that have changed. Return the objects."""
        machine = self.machine
        folder.mkdir(parents=True, exist_ok=True)
        real = REAL_FLAGS.get(machine.name, '') if not self.is_pc else machine.integers
        numbers = real if uses_reals else machine.integers
        every = [*f'{WARNINGS} {ALONE} {machine.target} {numbers}'.split(), *flags]
        with concurrent.futures.ThreadPoolExecutor(AT_ONCE) as pool:
            worked = list(
                pool.map(
                    lambda s: compiler.compile_one(folder, every, s, machine.compiler), sources
                )
            )
        if not all(worked):
            sys.exit('build: the compiler found mistakes')
        return [folder / f'{s.name}.o' for s in sources]

    def assemble(self, folder, source, include=()):
        """ "include" has the folders of the files that it brings in."""
        folder.mkdir(parents=True, exist_ok=True)
        thing = folder / f'{source.name}.o'
        folders = [f'-I{i}' for i in include]
        flags = self.machine.target.split()
        run(self.machine.compiler, *flags, '-c', source, '-o', thing, *folders)
        return thing

    def link(self, output, script, start, objects, symbols=()):
        """Make a flat file: no headers, but what the script puts first."""
        whole = output.with_suffix('.exe')
        names = [f'--defsym={name}={value}' for name, value in symbols]
        if self.is_pc:
            known = subprocess.run(['ld', '--help'], capture_output=True, check=True, text=True)
            has_windows = 'i386pe' in known.stdout
            kind = ['-m', 'i386pe', '--image-base', '0'] if has_windows else ['-m', 'elf_i386']
            linker, copier = 'ld', 'objcopy'
        else:
            kind = []
            linker = os.environ.get('LLD', 'ld.lld')
            copier = os.environ.get('OBJCOPY', 'llvm-objcopy')
        run(linker, *kind, *names, '-T', script, '-e', start, '-o', whole, *objects)
        run(copier, '-O', 'binary', whole, output)

    def port_sources(self):
        """The part of the port that goes in the Panos image."""
        others = tuple(n for n in NATIVE if n != self.machine.native)
        for folder in PORT_FOLDERS:
            for source in sorted((PORT / folder).glob('*.c')):
                if not source.name.startswith(NOT_FOR_BOX + others) and source.name != 'host.c':
                    yield source
        yield PORT / 'tests/stand_ins.c'

    def build_panos(self):
        box = self.output / 'box'
        native = self.machine.native
        renamed = {**RENAMED, f'{native}start.c': 'start_sync'}
        port = list(self.port_sources())
        windows = sorted((HERE / 'windows').glob('*.c'))
        # The library for native programs is all that uses the processor's real numbers.
        real = [
            s for s in port if s.parent.name == 'native' and s.name.startswith(('lib', 'pascal_'))
        ]
        usual = [s for s in port if s.name not in renamed and s not in real]
        own = [*(HERE / 'box').glob('*.c'), *sorted((HERE / 'filing').glob('*.c'))]
        objects = self.compile_all(box, [*own, *windows, *usual])
        for source in port:
            flags = [f'-D{n}=port_{n}' for n in [renamed.get(source.name)] if n]
            if flags or source in real:
                objects += self.compile_all(box, [source], flags, uses_reals=source in real)
        # These are for a machine of their own, but box/machine.h makes a box look enough like one.
        like_machine = [PORT / 'x86/keyboard.c', PORT / self.machine.exceptions]
        objects += self.compile_all(box, like_machine, ['-include', str(HERE / 'box/machine.h')])
        starts = [HERE / 'box/start.S', PORT / f'native/{native}start.S']
        starts += [PORT / name for name in self.machine.port_start]
        things = [self.assemble(box / 'start', s) for s in starts]
        self.link(self.output / 'panos.bin', HERE / 'shared/image.ld', 'start', [*things, *objects])

    def compiler_needs(self, folder):
        """What the compiler thinks that there always is."""
        if self.is_pc:
            return []
        things = [self.assemble(folder, PORT / name) for name in self.machine.port_start]
        return things + self.compile_all(folder, [PORT / 'system/compiler.c'])

    def build_small(self, output, folder, name):
        """Make NAME.bin from a folder and the window library. In one kernel a test has the monitor's name."""
        own = self.output / folder.name
        objects = self.compile_all(own, sorted(folder.glob('*.c')))
        objects += self.compile_all(self.output / 'windows', sorted((HERE / 'windows').glob('*.c')))
        objects += self.compiler_needs(self.output / 'needs')
        output.mkdir(parents=True, exist_ok=True)
        start = self.assemble(own, folder / 'start.S')
        self.link(output / f'{name}.bin', HERE / 'shared/image.ld', 'start', [start, *objects])

    def build_kernel(self, small):
        """Join the kernel and the images, one of which is in the folder "small"."""
        machine = self.machine
        kernel = self.output / 'kernel'
        own = HERE / 'kernel' / machine.kernel
        objects = self.compile_all(kernel, sorted((HERE / 'kernel').glob('*.c')))
        objects += self.compile_all(kernel / machine.kernel, sorted(own.glob('*.c')))
        # Some of the port's files have the same names as the kernel's.
        shared = [PORT / 'disc/blocks.c', PORT / 'disc/bytes.c']
        shared += [PORT / name for name in machine.drivers]
        objects += self.compile_all(kernel / 'port', shared)
        objects += self.compiler_needs(self.output / 'needs')
        boot = self.assemble(kernel, own / machine.boot)
        images = self.assemble(small, HERE / 'kernel/images.S', [small, self.output])
        places = {'load_address': machine.load_address, 'kernel_base': machine.kernel_base}
        self.link(
            small / 'pantheon.bin',
            own / 'kernel.ld',
            'start' if self.is_pc else 'start_address',
            [boot, *objects, images],
            [] if self.is_pc else [(n, hex(v)) for n, v in places.items()],
        )

    def build(self):
        self.build_panos()
        usual, rogue = self.output / 'usual', self.output / 'rogue'
        self.build_small(usual, HERE / 'monitor', 'monitor')
        self.build_small(rogue, HERE / 'tests/rogue', 'monitor')
        for small in usual, rogue:
            self.build_small(small, HERE / 'paint', 'paint')
            self.build_small(small, HERE / 'desk', 'desk')
            self.build_kernel(small)


def example_files():
    """The examples from panos/, which are on "host:" in Panos."""
    return {f.name: f.read_bytes() for f in sorted((HERE / 'panos').iterdir())}


def card_files(output):
    """What a Pi's card has beside the kernels: the examples, Acorn's disc, and pcc for both kernels."""
    return {
        **example_files(),
        'panos.dat': (PORT / 'discs/panos-1.40.dat').read_bytes(),
        'pantheon.pfs': bytes(12 << 20),  # room for a disc of Pantheon's own kind
        **pcc_files(output, 'box-arm'),
        **pcc_files(output, 'box-a64', 'pcc64'),
    }


def make_discs(output):
    """Make a disc with the examples for a PC, and a card for a Pi. QEMU wants the size of a card to be a power of 2."""
    examples = blank.fat16_with(example_files(), clusters=20000, root_sectors=16)
    (output / 'examples.img').write_bytes(examples)
    card = blank.fat16_with(card_files(output), clusters=31000, root_sectors=16, size=4)
    (output / 'examples_card.img').write_bytes(card.ljust(1 << (len(card) - 1).bit_length(), b'\0'))


def pcc_files(output, name, directory='pcc'):
    """Return the C99 compiler for a machine, if pcc/build.sh has made it. It is "pcc" in every box."""
    made = output.parent / 'pcc' / name
    if not (made / 'pcc.rif').exists():
        return {}
    return {
        f'{directory}/{p.relative_to(made).as_posix()}': p.read_bytes()
        for p in sorted(made.rglob('*'))
        if p.is_file()
    }


def make_pcc_disc(output):
    """Make a disc with the compiler for a PC. For a Pi it is on the card."""
    files = pcc_files(output, 'box')
    if files:
        (output / 'pcc.img').write_bytes(blank.fat16_with(files, clusters=8000, root_sectors=16))


def make_card(output):
    """Put together what a Pi's own program looks for. It chooses the kernel by its name."""
    card = output / 'card'
    card.mkdir(exist_ok=True)
    for machine, name in ('pi32', 'kernel.img'), ('pi32', 'kernel7.img'), ('pi64', 'kernel8.img'):
        shutil.copy(output / machine / 'usual/pantheon.bin', card / name)
    shutil.copy(HERE / 'kernel/pi/config.txt', card / 'config.txt')


def main():
    folder = sys.argv[1] if len(sys.argv) > 1 else HERE.parent / 'build/pantheon'
    where = pathlib.Path(folder).resolve()
    names = sys.argv[2:] or list(MACHINES)
    for name in names:
        # The PC's has always been in the folder itself.
        Builder(MACHINES[name], where if name == 'pc' else where / name).build()
        print('built', name)
    make_discs(where)
    make_pcc_disc(where)
    if 'pi32' in names and 'pi64' in names:
        make_card(where)


if __name__ == '__main__':
    main()
