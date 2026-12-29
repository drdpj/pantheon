"""Pantheon's own filing system, in boxes.   usage: filing.py KERNEL FOLDER

tests/filing/ tests the filing system itself much more. This sees that the kernel and the boxes use it as they should.
"""

import pathlib
import re
import sys
import time

from screen import PI, Screen, disc_with

kernel, folder = sys.argv[1], pathlib.Path(sys.argv[2]).resolve()
MEGABYTE = 1024 * 1024
BLOCK = 4096
HELLO = b'main() { printf("made here\\n"); }\n'

# A PC has a disc for it. A Pi's only card has it as a file, beside Acorn's disc.
if PI:
    drive = disc_with(folder, 'filing', {'hello.c': HELLO, 'pantheon.pfs': bytes(8 * MEGABYTE)})
    path, drives, number = folder / 'filing.img', [drive], 5
else:
    path = folder / 'filing-own.img'
    path.write_bytes(bytes(24 * MEGABYTE))
    first = disc_with(folder, 'filing', {'hello.c': HELLO})
    drives, number = [first, f'file={path.as_posix()},format=raw'], 1

checks = bad = 0


def start():
    t = Screen(kernel, drives)
    t.checks, t.bad = checks, bad
    return t


def stop(t):
    """The power goes as soon as this ends."""
    global checks, bad
    checks, bad = t.checks, t.bad


def check(t, answer='Nothing is wrong'):
    t.obey('pc:vdu 12')
    t.obey(f'pc:check {number}', 60)
    t.wait(answer, t.shows(answer))


def find_start():
    """Where the filing system begins in the image. Its first summary is in the block after that."""
    return re.search(rb'PFS1\x01\0\0\0', path.read_bytes()).start() - BLOCK


with start() as t:
    t.wait('the prompt', t.is_ready, 20)
    # Nothing is lost unless that is what the user says.
    t.obey('pc:discs')
    t.wait('no kind yet', t.shows('of no known kind') if not PI else t.shows('ADFS'))
    t.obey(f'pc:format {number}')
    t.wait('it asks', t.shows('would be lost'))
    t.obey('pc:format 0 yes')
    t.wait('not a FAT disc', t.shows('Not that one'))
    t.obey(f'pc:format {number} yes')
    t.obey('pc:vdu 12')
    t.obey('pc:discs')
    t.wait('now it has a kind', t.shows('PFS'))
    check(t)

    # Acorn's compiler works there, and what one box writes another sees at once.
    t.obey('pc:mkdir pfs:$.Work')
    t.obey('copy host:$.hello-c pfs:$.Work.hello-c')
    t.obey('.swd pfs:$.Work')
    t.obey('cc hello')
    t.obey('link hello c')
    t.type('hello\n')
    t.wait('the program', t.shows('made here'))
    t.choose(2)
    t.wait('box 2', t.is_ready)
    t.type('pfs:$.Work.hello\n')
    t.wait('the program in box 2', t.last('made here', '->'), 10)
    t.obey('pc:save pfs:$.Work.note-txt from box 2')
    t.choose(1)
    t.type('pc:cat note-txt\n')
    t.wait('box 1 sees that', t.shows('from box 2'))
    t.obey('pc:sync')
    t.obey('pc:save late-txt not yet written')
    stop(t)

# The last file may have gone with the power, but not the others, and the disc is whole.
with start() as t:
    t.wait('the prompt', t.is_ready, 20)
    check(t)
    t.obey('.swd pfs:$.Work')
    t.type('pc:cat note-txt\n')
    t.wait('it is still there', t.shows('from box 2'))
    # The kernel writes by itself after a moment.
    t.obey('pc:save later-txt written by itself')
    time.sleep(4)
    stop(t)

with start() as t:
    t.wait('the prompt', t.is_ready, 20)
    t.type('pc:cat pfs:$.Work.later-txt\n')
    t.wait('that one is there', t.shows('written by itself'))
    stop(t)

# Spoil a file's block, and both summaries.
image = bytearray(path.read_bytes())
begin = find_start()
at = image.rindex(b'written by itself')
image[at] ^= 0xFF
for block in 1, 2:
    image[begin + block * BLOCK + 200] ^= 0xFF
path.write_bytes(image)
with start() as t:
    t.wait('the prompt', t.is_ready, 20)
    t.obey(f'pc:repair {number}', 60)
    t.wait('it says what it did', t.shows('no summary'))
    t.wait('it is whole again', t.shows('Nothing is wrong'))
    t.obey('pc:vdu 12')
    t.type('pfs:$.Work.hello\n')
    t.wait('the program works', t.last('made here', '->'), 10)
    t.report()
