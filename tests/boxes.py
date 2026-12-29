"""Each box must go on by itself, whatever the others do.   usage: boxes.py KERNEL FOLDER"""

import sys
import time

from screen import Screen, disc_with, symbol

kernel, folder = sys.argv[1:3]
# Programs for the back end that makes x86 code. The first never ends or asks for anything. The
# second writes over Panos's own variables, which are after 16 MB.
drive = disc_with(
    folder,
    'boxes',
    {
        'forever.c': b'main() { int i; printf("begins\\n"); for (i = 0; ; i++) ; }\n',
        'wild.c': b'main() { int *p; for (p = (int *) 17301504; ; p++) *p = 0; }\n',
    },
)

with Screen(kernel, [drive]) as t:
    for box in 1, 2, 3:
        t.choose(box)
        t.wait(f'box {box}', t.shows(f'box {box}'))
        t.wait('the prompt', t.is_ready, 20)
    # Keys go to the box in front only.
    t.obey('pc:echo only here')
    t.box = 2
    t.wait('no keys for box 2', lambda: not t.shows('only here')(), 1)
    # F11 goes round all five windows, and comes back.
    t.press('f11')
    t.type('gone')
    t.press(*['f11'] * 4)
    t.box = 3
    t.obey('pc:echo went round')
    t.choose(1)
    # Shift is held in one box, and must not stay down there when another is in front.
    t.ask('sendkey shift-alt-2 100')
    time.sleep(0.3)
    t.box = 2
    t.obey('pc:echo small')
    t.choose(1)
    t.obey('pc:echo small')
    t.wait('Shift was let go', t.last('-> pc:echo small', 'small', '->'))

    # A program that never asks for anything can't stop the others, and Escape still ends it.
    t.obey('.swd host:$')
    t.obey('pc:native')
    for name in 'forever', 'wild':
        t.obey(f'cc {name}')
        t.obey(f'link {name} c')
    t.type('forever\n')
    t.wait('it begins', t.last('begins'))
    t.choose(2)
    t.obey('pc:echo still here', 3)
    t.choose(1)
    t.press('esc')
    t.wait('Escape ends it', t.is_ready)

    # An exception ends a command, and not the box.
    t.obey('pc:crash')
    t.wait('the report', t.shows('trap'))
    t.obey('pc:echo after')

    # A program that destroys Panos ends its box, and only that.
    free = symbol(kernel, 'memory_free_count')
    t.type('wild\n')
    t.wait('the box stops', lambda: t.has_stopped(1))
    t.choose(2)
    t.obey('pc:echo and here', 3)
    t.choose(1)
    t.press('ret')
    t.wait('it starts again', t.shows('box 1'))
    t.wait('with a prompt', t.is_ready)
    t.obey('pc:echo back again')

    # Memory must come back when a box ends.
    t.choose(3)
    counts = []
    for _ in range(12):
        t.press('alt-k')
        t.wait('it stops', lambda: t.has_stopped(3))
        counts += t.words(free, 1)
        t.press('ret')
        t.wait('it starts again', t.shows('box 3'))
        t.wait('with a prompt', t.is_ready)
    t.wait(f'memory comes back: {counts}', lambda: max(counts) - min(counts) < 64, 0.1)
t.report()
