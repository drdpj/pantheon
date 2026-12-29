"""Keys that are pressed while the machine starts must not stop later ones.   usage: early.py KERNEL FOLDER

A key can come while the BIOS is setting up the keyboard, and then the BIOS may leave it turned off. This happened about once
in 10 starts before the kernel had keyboard.c. Or many can come before Panos is ready for any.
"""

import sys
import time

from screen import Screen

STARTS = 14
kernel = sys.argv[1]
checks = bad = 0


def start(press_early):
    """Start the system, press some keys at once, and see that it obeys a command afterwards."""
    global checks, bad
    with Screen(kernel) as t:
        press_early(t)
        t.wait('the prompt', t.shows('->'), 20)
        t.press('ctrl-u')  # forgets the line
        t.obey('pc:echo all is well')
        t.wait('the answer', t.last('-> pc:echo all is well', 'all is well', '->'))
    checks += t.checks
    bad += t.bad


def press_many(t):
    for _ in range(300):
        t.ask('sendkey a 1')
    # QEMU's USB keyboard forgets what is too much for its queue, and that can be that the key was let go.
    t.wait('the prompt', t.shows('->'), 20)
    t.press('a')


def press_after(seconds):
    def press(t):
        time.sleep(seconds)
        t.press('alt-1')

    return press


start(press_many)
for number in range(STARTS):
    start(press_after(number % 7 * 0.015))
print(checks, 'checks,', bad, 'failed')
sys.exit(bad != 0)
