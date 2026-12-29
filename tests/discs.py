"""Boxes write to one disc at the same time, and it must stay whole.

usage: discs.py KERNEL FOLDER

ACORNDW can say where AcornDiskWrangler's command line program is. Then that looks for faults on the disc too.
"""

import os
import pathlib
import subprocess
import sys

from screen import HERE, Screen, new_disc

sys.path.insert(0, str(HERE.parent.parent / 'decompile/tests/disc'))

kernel, folder = sys.argv[1:3]
sys.argv = ['', '', '', folder]  # the next one looks at these, and it isn't used by itself here
from adfs_test import check_space

drive = new_disc(folder, 'discs')

with Screen(kernel, [drive]) as t:
    for box in 1, 2, 3:
        t.choose(box)
        t.wait('the prompt', t.is_ready, 20)
        t.obey('.swd adfs::0.$.PanosTests')
    t.choose(1)
    # What one box saves, another sees at once, and the other way round.
    t.obey('pc:save note-txt from box 1')
    t.choose(2)
    t.type('pc:cat note-txt\n')
    t.wait('box 2 sees it', t.shows('from box 1'))
    t.obey('pc:save note-txt from box 2')
    t.choose(1)
    t.type('pc:cat note-txt\n')
    t.wait('box 1 sees that', t.shows('from box 2'))
    # Both compile at once, which makes, writes and deletes files.
    for box in 1, 2, 3:
        t.choose(box)
        t.obey(f'pc:copy cworld-c try{box}-c')
        t.obey('pc:vdu 12')
    for _ in range(3):
        for box in 1, 2, 3:
            t.choose(box)
            t.type(f'cc try{box}\n')
        for box in 1, 2, 3:
            t.choose(box)
            t.wait(f'cc in box {box}', t.is_ready, 40)
    for box in 1, 2, 3:
        t.choose(box)
        t.obey(f'link try{box} c,pas')
        t.obey('pc:vdu 12')
        t.obey(f'try{box}')
        t.wait('the program works', t.shows('hello c world'))

# Every sector must be free, or in just one file.
disc = pathlib.Path(folder) / 'discs.dat'
size = (
    (HERE.parent.parent / 'decompile/discs/panos-1.40.dat').stat().st_size
)  # a Pi's card is larger
check_space(disc.read_bytes()[:size], 'discs', lost_space=True)
if 'ACORNDW' in os.environ:
    subprocess.run([os.environ['ACORNDW'], 'check', disc], check=True)
print('the disc is whole')
t.report()
