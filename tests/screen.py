"""Runs Pantheon in QEMU, presses its keys, and reads the text on each box's screen.

The other programs here use it. The port's typist.py does most of the work. The kernel's symbols say where the text of each
box is, so the kernel must be beside the file that build.py linked it from.

If PI is the name of one of QEMU's Raspberry Pis, such as raspi3b, the kernel is for that. QEMU_PI can say where
qemu-system-aarch64 is.
"""

import pathlib
import re
import shutil
import subprocess
import sys
import tempfile
import time

HERE = pathlib.Path(__file__).resolve().parent
sys.path.insert(0, str(HERE.parent.parent / 'decompile/tests'))
sys.path.insert(0, str(HERE.parent.parent / 'decompile/tests/disc'))
import blank
import typist
from mouse import Mouse

PI = typist.PI
# A kernel for AArch64 has more bits above these.
KERNEL_BASE, ADDRESS_BITS = 0xC0000000, 0xFFFFFFFF
PAGE = 4096
# These follow struct shared, in shared/calls.h.
COLOURS = 16 + 64 + 8 + 64
CURSOR = COLOURS + 4 * 256
CELLS = PAGE
SHARED_PAGES = 3


def symbol(kernel, name):
    """The physical address of something in the kernel."""
    listing = subprocess.run(
        ['llvm-nm' if PI else 'nm', pathlib.Path(kernel).with_suffix('.exe')],
        check=True,
        capture_output=True,
        text=True,
    ).stdout
    address = int(re.search(rf'^([0-9a-f]+) \w {name}$', listing, re.MULTILINE)[1], 16)
    return (address & ADDRESS_BITS) - KERNEL_BASE


def loadable(kernel):
    """QEMU puts a flat 32-bit image in another place than a real Pi does, unless it has the whole ELF file."""
    is_whole = PI and PI != 'raspi3b'
    return str(pathlib.Path(kernel).with_suffix('.exe')) if is_whole else kernel


class Screen(typist.Typist):
    """With the option "all", the kernel starts three boxes with Panos, the monitor and the paint program.

    Types at the box in front. "box" is the one whose text the checks look at."""

    def __init__(self, kernel, drives=(), options=(), pointer='usb-tablet', words='all'):
        self.places = symbol(kernel, 'box_places')
        self.box = 1
        self.folder = tempfile.gettempdir()
        self.mouse = Mouse()
        # A PC has a mouse, and a Pi has only what is plugged in, which "pointer" is for.
        usual = ['-device', pointer] if PI else ['-m', '256']
        options = [*usual, *self.mouse.options, *options]
        super().__init__(loadable(kernel), drives, words=words, options=options)

    def __enter__(self):
        super().__enter__()
        self.mouse.connect()
        return self

    def share(self, box, offset=0):
        """Where something in a box's shared memory is, or None if the box is free."""
        place = self.places + ((box - 1) * SHARED_PAGES + offset // PAGE) * 4
        page = self.words(place, 1)[0]
        return page + offset % PAGE if page else None

    def words(self, place, count):
        if place is None:
            return [0] * count
        line = self.ask(f'xp /{count}wx {place}').splitlines()[1]
        return [int(x, 16) for x in line.split(':')[1].split()]

    def cells(self, rows=25):
        """The text of a Panos screen. All of it is in one page."""
        place = self.share(self.box, CELLS)
        if place is None:
            return [0] * (rows * 80)
        return [
            int(x, 16)
            for line in self.ask(f'xp /{rows * 80}hx {place}').splitlines()
            if re.match(r'[0-9a-f]+: 0x', line)
            for x in line.split(':')[1].split()
        ]

    def cursor(self):
        """The row and column."""
        column, row = self.words(self.share(self.box, CURSOR), 2)
        return row, column

    def choose(self, number):
        """Bring a box to the front."""
        self.press(f'alt-{number}')
        self.box = number

    def shows(self, text):
        return lambda: any(text in r for r in self.rows())

    def is_ready(self):
        rows = [r for r in self.rows() if r]
        return rows[-1:] == ['->']

    def obey(self, command, seconds=20):
        """Type a command, and wait for the next prompt."""
        self.type(command)
        # A long one goes on in the next row, which can hide a space at the end of the first.
        shown = f'->{command}'.replace(' ', '')
        self.wait(
            f'typing {command}',
            lambda: ''.join(self.rows()[: self.cursor()[0] + 1]).replace(' ', '').endswith(shown),
        )
        self.press('ret')
        self.wait(command, lambda: command not in self.rows()[-1] and self.is_ready(), seconds)

    def has_stopped(self, box):
        """Whether there is nothing in it, or its screen says why it stopped, in two colours of the kernel's."""
        place = self.share(box, COLOURS)
        return place is None or self.words(place, 2) == [0x400000, 0xFFFFFF]

    def picture(self, path):
        """Keep a picture of the whole screen."""
        self.ask(f'screendump {pathlib.Path(path).as_posix()} -f png')

    def dots(self):
        """What is on the screen now: rows of (red, green, blue)."""
        path = pathlib.Path(self.folder) / f'{self.port}.ppm'
        path.unlink(missing_ok=True)
        self.ask(f'screendump {path.as_posix()}')
        while True:  # QEMU writes it a little later
            data = path.read_bytes() if path.exists() else b''
            head = data.split(b'\n', 3)
            if len(head) == 4:
                width, height = map(int, head[1].split())
                if len(head[3]) == width * height * 3:
                    break
            time.sleep(0.05)
        path.unlink()
        return Dots(width, head[3])


class Dots:
    def __init__(self, width, data):
        self.width, self.data = width, data

    def at(self, x, y):
        """The colour of a dot, as 0xRRGGBB."""
        place = (y * self.width + x) * 3
        return int.from_bytes(self.data[place : place + 3], 'big')

    def differences(self, other):
        """How many bytes aren't the same."""
        return sum(a != b for a, b in zip(self.data, other.data, strict=True))


def disc_with(folder, name, files):
    """Make a FAT disc with some files, one of which is Acorn's disc. Returns the same as new_disc."""
    acorn = (HERE.parent.parent / 'decompile/discs/panos-1.40.dat').read_bytes()
    disc = pathlib.Path(folder) / f'{name}.img'
    files = {**files, 'panos.dat': acorn}
    # Acorn's disc nearly fills the first of these.
    size = 1 if sum(map(len, files.values())) < 32_800_000 else 4
    clusters = 65000 if size == 1 else 31000
    disc.write_bytes(blank.fat16_with(files, clusters, root_sectors=16, size=size))
    return f'file={disc.as_posix()},format=raw'


def read_file(disc, name):
    """Read a file from a disc that disc_with made, which is FAT16. Returns b'' if it isn't there."""
    disc = disc.read_bytes()
    table_size, root_entries = (int.from_bytes(disc[at : at + 2], 'little') for at in (22, 17))
    cluster_size = disc[13] * 512
    root = (1 + table_size) * 512
    data = root + root_entries * 32

    def chain(cluster):
        found = b''
        while 2 <= cluster < 0xFFF0:
            start = data + (cluster - 2) * cluster_size
            found += disc[start : start + cluster_size]
            cluster = int.from_bytes(disc[512 + cluster * 2 : 514 + cluster * 2], 'little')
        return found

    found = disc[root:data]  # the directory, until it is the file
    for part in name.split('/'):
        slot = find_slot(found, part)
        if not slot:
            return b''
        found = chain(int.from_bytes(slot[26:28], 'little'))
    return found[: int.from_bytes(slot[28:32], 'little')]


def find_slot(directory, name):
    """Find a file's slot in a FAT directory, by its long name."""
    long_name = ''
    for at in range(0, len(directory), 32):
        slot = directory[at : at + 32]
        # The pieces of a long name come before the file, the last piece first.
        if slot[11] == 15:
            letters = slot[1:11] + slot[14:26] + slot[28:32]
            long_name = letters.decode('utf-16le').partition('\0')[0] + long_name
        elif slot[0] not in (0, 0xE5) and long_name == name:
            return slot
        else:
            long_name = ''
    return None


# The folder of pcc/build.sh with the programs for this machine, how its objects end, and the directory that a box looks for.
PCC_BOX, PCC_OBJECT, PCC_DIRECTORY = {
    'raspi0': ('box-arm', '.arm.o', 'pcc'),
    'raspi3b': ('box-a64', '.a64.o', 'pcc64'),
}.get(PI, ('box', '.o', 'pcc'))


def pcc_files(pcc):
    """What makes pcc a command in every box, for disc_with. "pcc" is the folder that build.sh made."""
    box = pathlib.Path(pcc) / PCC_BOX
    return {
        f'{PCC_DIRECTORY}/{p.relative_to(box).as_posix()}': p.read_bytes()
        for p in box.rglob('*')
        if p.is_file()
    }


def new_disc(folder, name):
    """Copy Acorn's disc, as nothing may change the port's own. Returns what QEMU wants for a drive."""
    disc = pathlib.Path(folder) / f'{name}.dat'
    shutil.copy(HERE.parent.parent / 'decompile/discs/panos-1.40.dat', disc)
    return f'file={disc.as_posix()},format=raw'
