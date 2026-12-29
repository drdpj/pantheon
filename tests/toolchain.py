"""Assemble and link in a box.   usage: toolchain.py KERNEL FOLDER PROGRAMS

pcc_programs.sh fills PROGRAMS/toolchain. as86 and link86 make themselves from what pcc made of their
sources, and must be the same as those made on this computer. Then panasm and panlink make a 32016
program, which must be the same as Acorn's own linker made.
"""

import pathlib
import sys

from screen import Screen, disc_with, read_file

kernel, folder, programs = sys.argv[1], sys.argv[2], pathlib.Path(sys.argv[3]) / 'toolchain'
kept = {p.name: p.read_bytes() for p in programs.iterdir()}

files = {name: file for name, file in kept.items() if not name.endswith('.s')}
PARTS = {'as': ('as_', 'x86_'), 'link': ('link_',)}
# disc_with can't have names as long as some of these.
sources = {}
for file_name in sorted(kept):
    if file_name.endswith('.s') and not file_name.startswith(('areas', 'arm_')):
        short = f'p{len(sources)}'
        sources[file_name[:-2]] = short
        files[f'{short}.s'] = kept[file_name]
for part in 'ab':
    files[f'{part}.s'] = kept[f'areas-{part}.s']


def parts_of(program):
    """The objects of a program, in the order in which build.sh joins them."""
    starts = [*PARTS[program], 'output', 'store']
    return ' '.join(
        f'{short}-o' for s in starts for name, short in sources.items() if name.startswith(s)
    )


commands = [f'as86 {short}-s' for short in sources.values()]
commands += [
    f'link86 -o new{program}-rif {parts_of(program)} pcc-lib' for program in ('as', 'link')
]
commands += [f'panasm -aof -o {part}-aof {part}-s' for part in 'ab']
commands += ['panlink -o newarea-rif a-aof b-aof -l adfs::0.$.PanosLib.Panos-lib']
results = {'newas.rif': 'as86.rif', 'newlink.rif': 'link86.rif', 'a.aof': 'areas-a.aof'}
results |= {'b.aof': 'areas-b.aof', 'newarea.rif': 'areas.rif'}

with Screen(kernel, [disc_with(folder, 'toolchain', files)]) as t:
    t.wait('the prompt', t.is_ready, 20)
    t.obey('.swd host:$')
    for command in commands:
        t.obey(command)
    bad = t.bad
for made, expected in results.items():
    same = read_file(pathlib.Path(folder) / 'toolchain.img', made) == kept[expected]
    print(made, 'is what it should be' if same else f'DIFFERS from {expected}')
    bad += not same
sys.exit(bool(bad))
