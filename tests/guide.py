"""Type the examples of docs/guide/guide.md into a box.   usage: guide.py KERNEL FOLDER [PCC]

Whatever the guide says that the machine answers must then be on the screen, and no command may end
with an error. Examples marked "shown" are left out, as they can't be tried like this, and so are
those marked "pcc" unless there is one. PCC is the folder that pcc/build.sh made.
"""

import pathlib
import re
import sys

from screen import HERE, Screen, disc_with, new_disc, pcc_files

kernel, folder = sys.argv[1], pathlib.Path(sys.argv[2]).resolve()
pcc = sys.argv[3] if len(sys.argv) > 3 else None
MEGABYTE = 1024 * 1024
text = (HERE.parent / 'docs/guide/guide.md').read_text(encoding='utf8')
wanted = ('', 'pcc') if pcc else ('',)
examples = [
    block.strip('\n').split('\n')
    for kind, block in re.findall(r'^```(\w*)\n(.*?)^```$', text, re.MULTILINE | re.DOTALL)
    if kind in wanted
]

# The same discs as try.cmd has.
own = folder / 'guide-own.img'
own.write_bytes(bytes(16 * MEGABYTE))
files = {p.name: p.read_bytes() for p in (HERE.parent / 'panos').iterdir()}
drives = [
    new_disc(folder, 'guide'),
    disc_with(folder, 'guide-work', files),
    f'file={own.as_posix()},format=raw',
]
if pcc:
    drives.append(disc_with(folder, 'guide-pcc', pcc_files(pcc)))

with Screen(kernel, drives) as t:
    t.wait('the prompt', t.is_ready, 20)
    for example in examples:
        for i, line in enumerate(example):
            if not line.startswith('-> '):
                continue
            answers = []
            for answer in example[i + 1 :]:
                if answer.startswith('-> '):
                    break
                answers.append(answer.strip())
            t.obey('pc:vdu 12')
            t.type(line[3:])
            t.press('ret')
            if answers and '(Y/N) : ' in answers[0]:
                question, _, reply = answers.pop(0).rpartition(' ')
                t.wait(question, t.shows(question))
                t.type(f'{reply}\n')
            # A text without a line end has the prompt after it.
            t.wait(line, lambda: t.rows()[t.cursor()[0]].endswith('->') and t.cursor()[0] != 0, 40)
            for answer in answers:
                t.wait(f'{line} answers {answer}', t.shows(answer), 5)
            t.wait(f'{line} is without errors', lambda: not t.shows('+++')(), 1)
            if '--show' in sys.argv:
                print('\n'.join(r for r in t.rows() if r))
    print(len(examples), 'examples')
    t.report()
