"""The desk: the dock, tiles, the buttons on windows, and the file browser.   usage: desk.py KERNEL FOLDER"""

import sys
import time

from screen import Screen, disc_with

kernel, folder = sys.argv[1:3]
FRONT, OTHER, LAMP, DESK = 0xFFC040, 0x445068, 0xFFC040, (0x28405C, 0x34506E)
DOCK, TILE = 1536, 64
PANOS, FILES, EDIT, PAINT, MONITOR = range(1, 6)  # the tiles, from the top
# Where the first window with the files opens, from window.c, and its list.
LEFT, TOP, ROW = 420, 120, 20
WIDTH, HEIGHT = 580, 440
FIRST = TOP + 54

files = {
    'hello.c': b'main() { printf("made here\\n"); }\n',
    'notes.txt': b'Notes for the desk\r\n',
}
drive = disc_with(folder, 'desk', files)

with Screen(kernel, [drive], words='') as t:
    mouse = t.mouse

    def shows(x, y, *colours):
        return lambda: t.dots().at(x, y) in colours

    def tile(number, button='left'):
        x, y = DOCK + 32, number * TILE + 32
        mouse.move(x, y)
        mouse.button(True, button)
        mouse.button(False, button)

    def lamp(number):
        return shows(DOCK + 56, number * TILE + 6, LAMP)

    def button(name):
        """Press one of the buttons of the files."""
        names = ['Up', 'New directory', 'Rename', 'Delete', 'Copy', 'Paste']
        left = LEFT + 8
        for n in names[: names.index(name)]:
            left += (len(n) + 2) * 8 + 4
        mouse.click(left + 10, TOP + 16)

    def files_front():
        mouse.click(LEFT + 300, TOP - 10)
        t.wait('the files in front', shows(LEFT + 260, TOP - 10, FRONT))

    def in_box_1(command, text, seconds=10):
        t.press('alt-1')
        t.box = 1
        t.obey('pc:vdu 12')
        t.obey(command, seconds)
        t.wait(f'{command} shows {text}', t.shows(text))

    t.wait('the prompt', t.is_ready, 20)
    t.wait('the dock', lamp(PANOS))
    t.wait('no lamp', lambda: not lamp(FILES)(), 1)
    t.obey('.swd host:$')
    t.obey('cc hello', 20)
    t.obey('link hello c', 20)

    # The cursor flashes in front, and there is none behind.
    def cursors():
        """What was seen under the prompt in half a second and more."""
        row, column = t.cursor()
        return {t.dots().at(10 + column * 8 + 3, 30 + row * 20 + 17) for _ in range(12)}

    t.wait('it flashes', lambda: len(cursors()) == 2)
    tile(FILES)
    t.wait('a window with files', shows(LEFT + 300, TOP - 10, FRONT))
    t.wait('its lamp', lamp(FILES))
    time.sleep(0.5)
    t.wait('no cursor behind', lambda: cursors() == {0}, 1)

    # Into the PC's disc, by its letter. Then a directory, and a copy in it.
    t.type('h\n')
    t.wait('files', shows(LEFT + 34, FIRST + 3 * ROW + 10, 0xF4F0E0, 0xE8E8F0, 0x101828), 3)
    button('New directory')
    t.type('made\n')
    in_box_1('pc:dir host:$', 'made  directory')
    files_front()
    t.type('n')
    button('Copy')
    t.type('m\n')
    button('Paste')
    in_box_1('pc:cat host:$.made.notes-txt', 'Notes for the desk')
    files_front()
    t.type('n')
    button('Rename')
    t.press(*['backspace'] * 9)
    t.type('other-txt\n')
    in_box_1('pc:cat host:$.made.other-txt', 'Notes for the desk')
    files_front()
    button('Delete')
    t.press('esc')
    in_box_1('pc:dir host:$.made', 'other-txt')
    files_front()
    button('Delete')
    t.press('ret')
    in_box_1('pc:dir host:$', 'made  directory')
    t.obey('pc:vdu 12')
    t.obey('pc:dir host:$.made')
    t.wait('it has gone', lambda: not t.shows('other-txt')(), 1)

    # A text and a program each go to a box of their own, in front.
    files_front()
    t.press('backspace')
    t.type('hh\n')  # there are hello-aof, hello-c and hello-rif, in this order
    t.box = 3
    t.wait('the text in Edit', t.shows('{ printf("made here'), 20)
    files_front()
    t.type('h\n')
    t.box = 4
    t.wait('the program', t.last('made here', '->'), 20)
    # It is Panos, in that directory.
    t.obey('pc:echo typing goes here')

    # A tile for a small window, and back.
    t.press('alt-1')
    mouse.click(620, 20)
    t.wait('a tile', shows(5, 956, 0x5A6C8C))
    t.wait('it has gone from its place', shows(100, 400, *DESK))
    mouse.click(30, 980)
    t.wait('it is back', shows(300, 20, FRONT))
    t.wait('no tile', shows(5, 956, *DESK))

    # As large as it can be, and back.
    files_front()
    mouse.click(LEFT + WIDTH - 30, TOP - 10)
    t.wait('it is large', shows(1400, 12, FRONT))
    t.wait('and drawn', shows(1000, 40, 0x2A3650), 3)
    mouse.click(1532 - 32, 12)
    t.wait('it is as before', shows(1400, 12, *DESK))
    t.wait('in the same place', shows(LEFT + 260, TOP - 10, FRONT))

    # The x closes what is in the box, and its lamp goes out.
    mouse.click(LEFT + WIDTH - 10, TOP - 10)
    t.wait('its lamp is out', lambda: not lamp(FILES)())
    tile(PAINT)
    t.wait('paint', lamp(PAINT))
    tile(MONITOR)
    t.wait('the monitor', lamp(MONITOR))
    # When every box is in use nothing more starts, and nothing breaks.
    for _ in range(9):
        tile(PANOS, 'right')
        time.sleep(0.2)
    t.choose(1)
    t.obey('pc:echo still here', 10)
t.report()
