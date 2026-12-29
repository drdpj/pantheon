"""Build Pantheon: the kernel, and the programs that its boxes run.

usage: build.py [OUTPUT_FOLDER]     which is ../build/pantheon if it isn't given

Needs gcc and ld for x86, as MinGW or Linux has them. Much of the C is the port's, in ../decompile.
The result is usual/pantheon.bin, for QEMU's -kernel or GRUB. rogue/ has another for the tests, with tests/rogue in place of
the monitor.
"""

import concurrent.futures
import pathlib
import subprocess
import sys

HERE = pathlib.Path(__file__).resolve().parent
PORT = HERE.parent / 'decompile'
sys.path.insert(0, str(PORT))
sys.path.insert(0, str(PORT / 'tests/disc'))
import blank
import compile as compiler

FLAGS = (
    '-std=c11 -O2 -Wall -Wextra -Wshadow -Wconversion -Werror -m32 -march=i686 -ffreestanding '
    '-fno-builtin -fno-stack-protector -fno-pic -fno-asynchronous-unwind-tables '
    '-fno-leading-underscore -mno-sse -fno-omit-frame-pointer -fno-optimize-sibling-calls'
).split()
AT_ONCE = 8

# The port's files that aren't for a box. The first two have others in their place, and the rest
# are for other processors.
NOT_FOR_BOX = ('system.c', 'discs.c', 'arm_', 'a64_')
PORT_FOLDERS = ('panos', 'cpu', 'programs', 'io', 'disc', 'native', 'system')


def port_sources():
    """The part of the port that goes in the Panos image."""
    for folder in PORT_FOLDERS:
        for source in sorted((PORT / folder).glob('*.c')):
            if not source.name.startswith(NOT_FOR_BOX):
                yield source
    yield PORT / 'tests/stand_ins.c'


# box/ has procedures of its own with these names, which use the port's.
RENAMED = {'library.c': 'library_find', 'load.c': 'native_run'}


def run(*command, cwd=None):
    subprocess.run([str(c) for c in command], check=True, cwd=cwd)


def compile_all(folder, sources, flags=()):
    """Compile C files, but only those that have changed. Return the objects."""
    folder.mkdir(parents=True, exist_ok=True)
    with concurrent.futures.ThreadPoolExecutor(AT_ONCE) as pool:
        worked = list(
            pool.map(lambda s: compiler.compile_one(folder, [*FLAGS, *flags], s), sources)
        )
    if not all(worked):
        sys.exit('build: the compiler found mistakes')
    return [folder / f'{s.name}.o' for s in sources]


def assemble(folder, source, include=()):
    """ "include" has the folders of the files that it brings in."""
    thing = folder / f'{source.name}.o'
    run('gcc', '-m32', '-c', source, '-o', thing, *(f'-I{i}' for i in include))
    return thing


def link(output, script, start, objects):
    """Make a flat file: no headers, but what the script puts first."""
    emulations = subprocess.run(['ld', '--help'], capture_output=True, check=True, text=True).stdout
    kind = ['-m', 'i386pe', '--image-base', '0'] if 'i386pe' in emulations else ['-m', 'elf_i386']
    whole = output.with_suffix('.exe')
    run('ld', *kind, '-T', script, '-e', start, '-o', whole, *objects)
    run('objcopy', '-O', 'binary', whole, output)


def build_panos(output):
    box = output / 'box'
    port = list(port_sources())
    windows = sorted((HERE / 'windows').glob('*.c'))
    usual = [s for s in port if s.name not in RENAMED]
    objects = compile_all(box, [*(HERE / 'box').glob('*.c'), *windows, *usual])
    for source in port:
        if source.name in RENAMED:
            name = RENAMED[source.name]
            objects += compile_all(box, [source], [f'-D{name}=port_{name}'])
    # These two are for a PC, but box/pc.h makes a box look enough like one.
    like_pc = [PORT / 'x86' / f'{name}.c' for name in ('exceptions', 'keyboard')]
    objects += compile_all(box, like_pc, ['-include', str(HERE / 'box/pc.h')])
    start = assemble(box, HERE / 'box/start.S')
    native = assemble(box, PORT / 'native/x86_start.S')
    link(output / 'panos.bin', HERE / 'shared/image.ld', 'start', [start, native, *objects])


def build_small(output, folder, name):
    """Make NAME.bin from a folder and the window library. In one kernel a test has the monitor's name."""
    objects = compile_all(output / folder.name, sorted(folder.glob('*.c')))
    objects += compile_all(output / 'windows', sorted((HERE / 'windows').glob('*.c')))
    start = assemble(output / folder.name, folder / 'start.S')
    link(output / f'{name}.bin', HERE / 'shared/image.ld', 'start', [start, *objects])


def build_kernel(output, small):
    """Join the kernel and the images, one of which is in the folder "small"."""
    kernel = output / 'kernel'
    drivers = [PORT / 'x86' / f'{name}.c' for name in ('ata', 'date', 'serial', 'sound')]
    shared = [PORT / 'disc' / f'{name}.c' for name in ('blocks', 'bytes')]
    objects = compile_all(kernel, [*(HERE / 'kernel').glob('*.c'), *drivers])
    # bytes.c has the same name as one of the kernel's, so these are in a folder of their own.
    objects += compile_all(output / 'kernel/disc', shared)
    boot = assemble(kernel, HERE / 'kernel/boot.S')
    images = assemble(small, HERE / 'kernel/images.S', [small, output])
    link(small / 'pantheon.bin', HERE / 'kernel/kernel.ld', 'start', [boot, *objects, images])


def make_work_disc(output):
    """Make a disc with the examples from panos/, which is "host:" in Panos."""
    files = {f.name: f.read_bytes() for f in sorted((HERE / 'panos').iterdir())}
    output.write_bytes(blank.fat16_with(files, clusters=20000, root_sectors=16))


if __name__ == '__main__':
    folder = sys.argv[1] if len(sys.argv) > 1 else HERE.parent / 'build/pantheon'
    where = pathlib.Path(folder).resolve()
    build_panos(where)
    usual, rogue = where / 'usual', where / 'rogue'
    build_small(usual, HERE / 'monitor', 'monitor')
    build_small(rogue, HERE / 'tests/rogue', 'monitor')
    for output in usual, rogue:
        build_small(output, HERE / 'paint', 'paint')
    build_kernel(where, usual)
    build_kernel(where, rogue)
    make_work_disc(where / 'examples.img')
    print('built')
