"""An ordinary mouse, for PS/2 or for USB on a Pi, which only says how far it has moved.   usage: plain_mouse.py KERNEL FOLDER"""

import sys
import time

from screen import PI, Screen

FRONT = 0xFFC040


def move(screen, times, across, down):
    """QEMU forgets movements that come too fast, as a real mouse does."""
    for _ in range(times):
        screen.ask(f'mouse_move {across} {down}')
        time.sleep(0.04)


options = [] if PI else ['-machine', 'vmport=off']
with Screen(sys.argv[1], options=options, pointer='usb-mouse') as t:
    t.wait('the prompt', t.is_ready, 20)
    t.wait('the paint window', lambda: t.dots().at(1300, 380) == 0xFFFFFF, 10)
    # The pointer begins in the middle, at 800, 512. The title of the paint window is at 1300, 170.
    move(t, 10, 50, 0)
    move(t, 19, 0, -18)
    t.ask('mouse_button 1')
    t.wait('it is chosen', lambda: t.dots().at(1400, 170) == FRONT)
    move(t, 10, -30, 40)
    t.ask('mouse_button 0')
    t.wait('it has moved', lambda: t.dots().at(1100, 570) == FRONT)
    # Once the button is up it stays there.
    move(t, 5, 0, -40)
    t.wait('it stays', lambda: t.dots().at(1100, 570) == FRONT)
    t.press('alt-1')
    t.obey('pc:echo still here')
t.report()
