"""Programs that are started by themselves, from the files or the dock.   usage: start.py KERNEL FOLDER

One with windows must show only those. One that writes something gets a Panos screen for that, and only then. And there can
be as many as there is memory for.
"""

import sys
import time

from screen import HERE, PI, Screen, disc_with, symbol

kernel, folder = sys.argv[1:3]
FRONT, LAMP, WHITE = 0xFFC040, 0xFFC040, 0xFFFFFF
DESK = (0x28405C, 0x34506E)
DOCK, TILE = 1536, 64
PANOS, FILES, EDIT, PAINT, MONITOR = range(1, 6)
# Where the files open, as they are in box 2, and then a program in box 3. window.c has both.
LEFT, TOP = 420, 120
PROGRAM = (240, 300)
SCREEN_3 = (230, 490)  # of the Panos screen of box 3
MANY = 12 if PI else 40

files = {
    'window.h': (HERE.parent / 'panos/window.h').read_bytes(),
    'w.c': (HERE.parent / 'panos/hello.c').read_bytes(),  # opens a window, and says nothing
    's.c': b'main() { printf("it says this\\n"); }\n',
    'k.c': b'main() { int c; c = getchar(); printf("key %d\\n", c); }\n',
    'x.c': b'main() { int *p; p = (int *) 0x70000000; *p = 1; }\n',
    'n.c': b'main() { }\n',
}

with Screen(kernel, [disc_with(folder, 'start', files)], words='') as t:
    mouse = t.mouse
    free = symbol(kernel, 'memory_free_count')

    def shows(x, y, *colours):
        return lambda: t.dots().at(x, y) in colours

    def tile(number, button='left'):
        mouse.move(DOCK + 32, number * TILE + 32)
        mouse.button(True, button)
        mouse.button(False, button)

    def is_free(box):
        return lambda: t.share(box) is None

    def open_file(name):
        """Choose a file by its first letter, and open it. The program comes after its source, and "-aof" before that."""
        mouse.click(LEFT + 300, TOP - 10)
        t.wait('the files in front', shows(LEFT + 260, TOP - 10, FRONT))
        t.press(name, name, name)
        t.press('ret')

    t.wait('the prompt', t.is_ready, 20)
    t.obey('.swd host:$')
    for name in 'w', 's', 'k', 'x', 'n':
        t.obey(f'cc {name}')
        t.obey(f'link {name} c')
    tile(FILES)
    t.wait('the files', shows(LEFT + 300, TOP - 10, FRONT))
    time.sleep(0.5)
    t.type('h\n')

    # A window, and no Panos screen, not even behind it. The x ends it all.
    t.box = 3
    open_file('w')
    t.wait('its window', shows(PROGRAM[0] + 150, PROGRAM[1] + 80, WHITE))
    t.wait('in front', shows(PROGRAM[0] + 150, PROGRAM[1] - 10, FRONT))
    t.wait('no Panos screen', shows(SCREEN_3[0] + 500, SCREEN_3[1] + 400, *DESK), 1)
    mouse.click(PROGRAM[0] + 310, PROGRAM[1] - 10)
    t.wait('its box is free', is_free(3))

    # One that writes, and then Panos is there for the user.
    open_file('s')
    t.wait('what it says', t.last('it says this', '->'))
    t.wait('nothing before that', lambda: t.rows()[0] == 'it says this', 1)
    t.wait('on the screen', shows(SCREEN_3[0] + 100, SCREEN_3[1] - 10, FRONT))
    t.obey('pc:echo typing goes here')
    # It is in the directory of the files.
    t.obey('pc:vdu 12')
    t.obey('pc:cat s-c')
    t.wait('the same directory', t.shows('it says this'))
    mouse.click(SCREEN_3[0] + 630, SCREEN_3[1] - 10)
    t.wait('closed', is_free(3))

    # One that waits for a key needs a screen, or nobody could press one.
    open_file('k')
    t.wait('a screen', shows(SCREEN_3[0] + 100, SCREEN_3[1] - 10, FRONT))
    t.type('a\n')
    t.wait('it has the key', t.shows('key 97'))
    mouse.click(SCREEN_3[0] + 630, SCREEN_3[1] - 10)
    t.wait('closed again', is_free(3))

    # An error can be read. One that does nothing leaves nothing.
    open_file('x')
    t.wait('the report', t.shows('trap'))
    mouse.click(SCREEN_3[0] + 630, SCREEN_3[1] - 10)
    t.wait('closed after an error', is_free(3))
    open_file('n')
    time.sleep(1)
    t.wait('nothing is left', is_free(3))

    # Edit goes when the user leaves it.
    tile(EDIT)
    t.wait('Edit', t.shows('Press SHIFT with ESCAPE'), 20)
    t.press('shift-f3')
    time.sleep(0.5)
    t.type('y\n')
    t.wait('its box is free too', is_free(3), 10)

    # At the prompt it is like any other command, and Escape in Panos's window ends it.
    t.choose(1)
    t.type('pc:paint\n')
    t.wait('a window beside Panos', shows(260, 800, WHITE))
    mouse.click(300, 20)
    t.press('esc')
    t.wait('Escape', t.is_ready)
    t.wait('it has gone', shows(260, 800, *DESK))

    # Many at once, and then the memory of all of them comes back.
    before = t.words(free, 1)[0]
    for n in range(MANY):
        tile(PAINT, 'right')
        t.wait(f'number {n + 1}', lambda box=n + 3: not is_free(box)(), 10)
    t.wait('the last has a window', lambda: t.share(MANY + 2) is not None)
    time.sleep(4)
    used = before - t.words(free, 1)[0]
    t.choose(1)
    t.obey('pc:echo still here', 20)
    boxes = range(3, MANY + 3)
    for _ in range(3 * MANY):
        if all(t.has_stopped(box) for box in boxes):
            break
        tile(PAINT)  # brings one that is running to the front
        time.sleep(0.2)
        t.press('alt-k')
    t.wait('all have stopped', lambda: all(t.has_stopped(box) for box in boxes))
    # What is left is a page or two for each message.
    t.wait('their memory is free', lambda: before - t.words(free, 1)[0] < used / 10)
    print(MANY, 'at once, with', used * 4 // MANY, 'KB each')
t.report()
