"""Run programs that pcc made, in Pantheon, and compare what they write.

usage: pcc.py KERNEL FOLDER PROGRAMS

PROGRAMS is a folder. Each NAME.rif there is run, if there is a NAME.expected beside it. pcc_programs.sh fills it.
"""

import concurrent.futures
import difflib
import pathlib
import sys

from screen import Screen, disc_with

kernel, folder, programs = sys.argv[1], sys.argv[2], pathlib.Path(sys.argv[3])


def read_file(disc, name):
    """Read a file from the root of a disc that disc_with made: FAT16, with one sector in a cluster."""
    disc = disc.read_bytes()
    table_size, root_entries = (int.from_bytes(disc[at : at + 2], 'little') for at in (22, 17))
    root = (1 + table_size) * 512
    data = root + root_entries * 32
    long_name = ''
    for at in range(root, data, 32):
        if disc[at + 11] == 15:  # a long name comes before its file. These need only one piece
            letters = disc[at + 1 : at + 11] + disc[at + 14 : at + 26] + disc[at + 28 : at + 32]
            long_name = letters.decode('utf-16le').partition('\0')[0]
        elif long_name == name:
            cluster = int.from_bytes(disc[at + 26 : at + 28], 'little')
            size = int.from_bytes(disc[at + 28 : at + 32], 'little')
            found = b''
            while 2 <= cluster < 0xFFF0:
                start = data + (cluster - 2) * 512
                found += disc[start : start + 512]
                cluster = int.from_bytes(disc[512 + cluster * 2 : 514 + cluster * 2], 'little')
            return found[:size]
    return b''


def clean(text):
    """Leave out what depends on how much memory there is, and empty lines."""
    return [
        line.rstrip() for line in text.splitlines() if line.strip() and not line.startswith('heap ')
    ]


def run(name):
    """Run a program in a system of its own. Return the differences, as text."""
    program = (programs / f'{name}.rif').read_bytes()
    drive = disc_with(folder, f'pcc-{name}', {f'{name}.rif': program})
    with Screen(kernel, [drive]) as t:
        t.wait('the prompt', t.is_ready, 20)
        t.obey('.swd host:$')
        t.obey('pc:vdu 12')
        t.obey(f'{name} abc -output {name}-out', 25)
        if t.bad:
            return ['it never ended, or could not begin']
    want = clean((programs / f'{name}.expected').read_text(encoding='latin-1'))
    got = read_file(pathlib.Path(folder) / f'pcc-{name}.img', f'{name}.out').decode('latin-1')
    changes = difflib.unified_diff(want, clean(got), lineterm='', n=0)
    return [c for c in changes if c[:3] not in ('---', '+++', '@@ ')]


names = sorted(p.stem for p in programs.glob('*.expected') if p.with_suffix('.rif').exists())
with concurrent.futures.ThreadPoolExecutor(5) as pool:
    results = dict(zip(names, pool.map(run, names), strict=True))
for name, changes in results.items():
    print(name, 'DIFFERS:' if changes else 'writes what it should')
    for change in changes[:12]:
        print('   ', change)
bad = sum(map(bool, results.values()))
print(len(names), 'programs,', bad, 'differ')
sys.exit(bool(bad) or not names)
