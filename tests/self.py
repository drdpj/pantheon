"""Have pcc compile itself in a box.   usage: self.py KERNEL FOLDER PCC PART

PCC is the folder that pcc/build.sh made. Each object must be the same as the one that was made on
this computer, and so must the programs. PART is 0 to 3, so that four machines can share the work.
The first one compiles and links the preprocessor, and links the compiler from this computer's
objects. The others compile the compiler.
"""

import pathlib
import sys

from screen import PCC_BOX, PCC_OBJECT, Screen, disc_with, pcc_files, read_file

PARTS = 4
IN_ONE_LINE = 3

kernel, folder, pcc, part = sys.argv[1], pathlib.Path(sys.argv[2]), sys.argv[3], int(sys.argv[4])
own = pathlib.Path(pcc) / 'self'
program = 'ccom' if part else 'cpp'

files = pcc_files(pcc)
sources = sorted((own / program).glob('*.c'), key=lambda p: -p.stat().st_size)
files |= {f'{program}/{p.name}': p.read_bytes() for p in (own / program).glob('*.[ch]')}
if part:
    # The largest is with the smallest, as the sizes are the best guess at the time.
    ways = [*range(1, PARTS), *range(PARTS - 1, 0, -1)]
    sources = [p for i, p in enumerate(sources) if ways[i % len(ways)] == part]
else:
    # A line at the prompt can't hold all of their own names.
    objects = sorted((own / 'ccom').glob(f'*.c{PCC_OBJECT}'))
    files |= {f'link/{i}.o': p.read_bytes() for i, p in enumerate(objects)}

with Screen(kernel, [disc_with(folder, f'self{part}', files)]) as t:
    t.wait('the prompt', t.is_ready, 20)
    t.obey(f'.swd host:$.{program}')
    for i in range(0, len(sources), IN_ONE_LINE):
        t.obey(f'pcc +c {" ".join(p.name for p in sources[i : i + IN_ONE_LINE])}', 100)
    if not part:
        t.obey(f'pcc +o cpp.rif {" ".join(p.stem + ".o" for p in sorted(sources))}')
        t.obey('.swd host:$.link')
        t.obey(f'pcc +o ccom.rif {" ".join(f"{i}.o" for i in range(len(objects)))}')
    bad = t.bad
    if bad:
        print('\n'.join(row for row in t.rows() if row))

image = folder / f'self{part}.img'
results = {f'{program}/{p.stem}.o': own / program / f'{p.name}{PCC_OBJECT}' for p in sources}
if not part:
    results |= {'cpp/cpp.rif': pathlib.Path(pcc) / PCC_BOX / 'cpp.rif'}
    results |= {'link/ccom.rif': pathlib.Path(pcc) / PCC_BOX / 'ccom.rif'}
for made, expected in results.items():
    is_same = read_file(image, made) == expected.read_bytes()
    print(made, 'is the same' if is_same else 'DIFFERS')
    bad += not is_same
image.unlink()
sys.exit(bool(bad))
