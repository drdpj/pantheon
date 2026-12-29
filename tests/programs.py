"""Programs that are compiled in Panos must be able to have windows.   usage: programs.py KERNEL FOLDER"""

import sys

from screen import HERE, Screen, disc_with

kernel, folder = sys.argv[1:3]
WHITE, PAPER, FRONT, BLUE = 0xFFFFFF, 0xF4F0E0, 0xFFC040, 0x0000FF
# Where the first window of box 1 opens, from window.c in the kernel, and the next is 28 away.
LEFT, TOP, STEP = 60, 600, 28

files = {f.name: f.read_bytes() for f in (HERE.parent / 'panos').iterdir()}
START = b'#include "window-h"\nmain() { int w, v; struct window_event e; int *p;\n'
OPEN = b'w = window_open("Test", 200, 150, WINDOW_CAN_CLOSE); window_block(w, 0, 0, 200, 150, 255);'
files |= {
    # Ends without closing its two windows.
    'leaves.c': START + OPEN + b'window_changed(w);\nv = window_open("Two", 200, 150, 0);\n'
    b'window_changed(v); window_next_event(&e, 100); printf("windows %d %d\\n", w, v); }\n',
    # Never asks for an event, or for anything else.
    'busy.c': START + OPEN + b'window_changed(w); for (v = 0; ; v++) ; }\n',
    # Does something wrong while it has a window.
    'wrong.c': START + OPEN + b'window_changed(w); window_next_event(&e, 100);\n'
    b'p = (int *) 0x70000000; *p = 1; }\n',
    # Uses numbers and sizes that make no sense, and then the dots themselves.
    'odd.c': START + b'printf("%d %d %d %d\\n", window_open("x", 5, 5, 0), window_changed(9),\n'
    b'window_close(-1), window_dots(3) != 0);\n' + OPEN + b'\n'
    b'window_block(w, -50, -50, 5000, 100, 0xFFFFFF); window_line(w, -9, 99, 900, 99, 3, 0);\n'
    b'p = window_dots(w); p[100 * window_row(w) + 199] = 0xFF00FF; window_changed(w);\n'
    b'do window_next_event(&e, 1000); while (e.kind != WINDOW_CLOSING); }\n',
}

with Screen(kernel, [disc_with(folder, 'programs', files)]) as t:
    mouse = t.mouse

    def shows(x, y, *colours):
        return lambda: t.dots().at(x, y) in colours

    def run(name):
        t.obey('pc:vdu 12')
        t.type(name + '\n')

    def no_windows():
        """Where they would be there is the desk."""
        t.wait('its windows have gone', shows(LEFT + 100, TOP + 100, 0x28405C, 0x34506E))

    t.wait('the prompt', t.is_ready, 20)
    t.obey('.swd host:$')
    for name in 'hello', 'clock', 'leaves', 'busy', 'wrong', 'odd':
        t.obey(f'cc {name}')
        t.obey(f'link {name}')

    # The x ends it, as the program asks for that. Panos then has the keyboard again.
    run('hello')
    t.wait('a window', shows(LEFT + 150, TOP + 80, WHITE))
    t.wait('in front', shows(LEFT + 150, TOP - 10, FRONT))
    mouse.click(LEFT + 310, TOP - 10)
    t.wait('the prompt again', t.is_ready)
    no_windows()
    t.obey('pc:echo typing')

    # Another size. The program draws it again.
    run('clock')
    t.wait('the clock', shows(LEFT + 20, TOP + 20, PAPER))
    mouse.drag((LEFT + 236, TOP + 236), (LEFT + 396, TOP + 296))
    t.wait('a larger one', shows(LEFT + 380, TOP + 280, PAPER))
    mouse.click(LEFT + 390, TOP - 10)
    t.wait('the end of the clock', t.is_ready)
    no_windows()

    run('leaves')
    t.wait('it says which', t.last('-> leaves', 'windows 0 1', '->'))
    no_windows()

    # Escape in Panos's window stops a program that takes no notice of anything.
    run('busy')
    t.wait('a blue window', shows(LEFT + 100, TOP + 100, BLUE))
    mouse.click(300, 20)
    t.press('esc')
    t.wait('Escape', t.is_ready)
    no_windows()

    run('wrong')
    t.wait('the report', t.shows('trap'))
    t.wait('and the prompt', t.is_ready)
    no_windows()

    run('odd')
    t.wait('refusals', t.shows('-2 -3 -3 0'))
    t.wait('drawing stays inside', shows(LEFT + 198, TOP + 40, WHITE))
    t.wait('and not outside', lambda: t.dots().at(LEFT + 230, TOP + 40) != WHITE)
    t.wait('a dot', shows(LEFT + 199, TOP + 100, 0xFF00FF))
    mouse.click(LEFT + 190, TOP - 10)
    t.wait('its end', t.is_ready)
    # The same number of window again, with no events left from the last.
    run('hello')
    t.wait('a window again', shows(LEFT + 150, TOP + 80, WHITE))
    mouse.click(LEFT + 310, TOP - 10)
    t.wait('the prompt at the end', t.is_ready)
t.report()
