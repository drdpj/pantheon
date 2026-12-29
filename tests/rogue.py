"""A box may do its worst, and the others must go on.   usage: rogue.py KERNEL FOLDER [MEGABYTES]

KERNEL must be the one with tests/rogue in place of the monitor. MEGABYTES is how much memory
the PC has. A Pi has what it has. With less than 96, the rogue can use up all of it, and then other boxes may lose what they are doing. But
the kernel must still go on.
"""

import sys
import time

from screen import PI, SHARED, Screen, new_disc, symbol

kernel, folder = sys.argv[1:3]
memory = sys.argv[3] if len(sys.argv) > 3 else '256'
SECONDS = 25

with Screen(kernel, [new_disc(folder, f'rogue{memory}')], [] if PI else ['-m', memory]) as t:
    t.wait('the prompt', t.is_ready, 20)
    free = symbol(kernel, 'memory_free_count')

    def counts():
        """How many things it has tried, and how many were exceptions."""
        return t.words(t.share(4) + SHARED - 8, 2)

    first, end = counts(), time.time() + SECONDS
    t.obey('.swd adfs::0.$.PanosTests')
    round_ = 0
    while time.time() < end:
        round_ += 1
        t.choose(round_ % 3 + 1)
        t.obey(f'pc:echo round {round_}', 5)
        t.wait('the answer', t.shows(f'round {round_}'))
    last = counts()
    print('things tried:', last[0], ' exceptions:', last[1], ' free pages:', t.words(free, 1)[0])
    t.wait('it is still trying', lambda: last[0] > first[0] and last[1] > first[1], 0.1)
    t.wait('and still is', lambda: counts()[0] != last[0])
t.report()
