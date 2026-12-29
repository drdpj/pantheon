"""Compile C with pcc, to native programs for Pantheon and Panos.

usage: pcc.py [OPTIONS] FILE.c|FILE.o ...

  -o OUTPUT      the result. A program is FILE.rif if this isn't given
  -c             stop at an object file, FILE.o
  -S             stop at the assembly language, FILE.s
  -D, -U, -I     as for any C compiler
  --names        show which names the program wants from the system
  --tools PLACE  what build.sh made, if that isn't ../../build/pcc
  --library      these are parts of the library itself
  --arm          for a Raspberry Pi with the 32-bit kernel, and not for a PC
  --arm64        for one with the 64-bit kernel

In Panos the program "hello.rif" on a FAT disc is hello. This works on Linux. On Windows it runs
itself again in Ubuntu (WSL).
"""

import argparse
import pathlib
import shutil
import subprocess
import sys
import tempfile

HERE = pathlib.Path(__file__).resolve().parent
# char has no sign, as in Acorn's compiler and on the Raspberry Pi.
COMPILER = ['-xuchar', '-xtemps', '-xdeljumps', '-xinline']
PREDEFINED = {
    '__PCC__': 1,
    '__panos__': 1,
    '__pantheon__': 1,
    '__STDC_VERSION__': '199901L',
    '_ACORN': '',
}

# pcc itself always writes what x86 would do. asarm and asa64 make ARM code of that.
MACHINES = {
    'x86': {'name': '__i386__', 'assembler': 'as86', 'library': 'pcc.lib'},
    'arm': {'name': '__arm__', 'assembler': 'asarm', 'library': 'pcc-arm.lib'},
    'a64': {'name': '__aarch64__', 'assembler': 'asa64', 'library': 'pcc-a64.lib'},
}


def in_linux(arguments):
    """Run this in WSL. The folder is the same, so names of files that are in it needn't change."""
    here = subprocess.run(
        ['wsl', '-d', 'Ubuntu', 'wslpath', '-a', str(HERE / 'pcc.py').replace('\\', '/')],
        capture_output=True,
        check=True,
        text=True,
    ).stdout.strip()
    arguments = [a.replace('\\', '/') for a in arguments]
    return subprocess.run(
        ['wsl', '-d', 'Ubuntu', 'python3', here, *arguments], check=False
    ).returncode


def run(*command):
    if subprocess.run([str(c) for c in command], check=False).returncode:
        sys.exit(1)


class Compiler:
    def __init__(self, options, work):
        self.options, self.work = options, work
        self.tools = pathlib.Path(options.tools)
        self.count = 0
        self.machine = MACHINES[options.machine]

    def new(self, suffix):
        self.count += 1
        return self.work / f'{self.count}{suffix}'

    def panos_names(self):
        """A folder with the headers by the names that they have in Panos, such as "stdio-h"."""
        folder = self.work / 'panos'
        if not folder.exists():
            folder.mkdir()
            for header in (self.tools / 'include').glob('*.h'):
                shutil.copyfile(header, folder / f'{header.stem}-h')
        return folder

    def preprocess(self, source):
        result = self.new('.i')
        names = [f'-D{n}={v}' for n, v in {**PREDEFINED, self.machine['name']: 1}.items()]
        # The library's main sets up its files, and then calls the program's.
        names += [] if self.options.library else ['-Dmain=ansi_main']
        given = [f'-{k}{v}' for k in 'DUI' for v in getattr(self.options, k)]
        places = ['-S', self.tools / 'include', '-S', self.panos_names()]
        run(self.tools / 'cpp', *names, *given, *places, source, result)
        return result

    def compile(self, source):
        """Return an object file, or assembly language if that was wanted."""
        source = pathlib.Path(source)
        if source.suffix == '.o':
            return source
        assembly = source
        if source.suffix == '.c':
            assembly = self.new('.s')
            run(self.tools / 'ccom', *COMPILER, self.preprocess(source), assembly)
        if self.options.S:
            return assembly
        result = self.new('.o')
        run(self.tools / self.machine['assembler'], assembly, '-o', result)
        return result

    def link(self, objects, output):
        """Join everything with what it needs of the library, and make the program."""
        names = ['-names'] if self.options.names else []
        library = self.tools / self.machine['library']
        run(self.tools / 'link86', '-o', output, *names, *objects, library)


def options():
    parser = argparse.ArgumentParser(
        description=__doc__, formatter_class=argparse.RawDescriptionHelpFormatter
    )
    parser.add_argument('files', nargs='+')
    parser.add_argument('-o', dest='output')
    parser.add_argument('-c', action='store_true')
    parser.add_argument('-S', action='store_true')
    for name in 'DUI':
        parser.add_argument(f'-{name}', action='append', default=[])
    parser.add_argument('--names', action='store_true')
    parser.add_argument('--tools', default=HERE.parent.parent / 'build/pcc')
    parser.add_argument('--library', action='store_true')
    machine = parser.add_mutually_exclusive_group()
    machine.add_argument('--arm', dest='machine', action='store_const', const='arm')
    machine.add_argument('--arm64', dest='machine', action='store_const', const='a64')
    parser.set_defaults(machine='x86')
    return parser.parse_args()


def main():
    if sys.platform == 'win32':
        sys.exit(in_linux(sys.argv[1:]))
    given = options()
    with tempfile.TemporaryDirectory() as work:
        compiler = Compiler(given, pathlib.Path(work))
        results = [compiler.compile(f) for f in given.files]
        if given.c or given.S:
            for source, result in zip(given.files, results, strict=True):
                name = pathlib.Path(source).with_suffix(result.suffix).name
                shutil.copyfile(result, given.output or name)
            return
        output = given.output or pathlib.Path(given.files[0]).with_suffix('.rif').name
        compiler.link(results, output)


if __name__ == '__main__':
    main()
