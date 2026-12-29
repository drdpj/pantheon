"""Windows: moving, choosing, drawing in, stretching and closing them.   usage: windows.py KERNEL FOLDER"""

import random
import sys
import time

from screen import Screen, new_disc

kernel, folder = sys.argv[1:3]
# Colours of the kernel's, in frame.c, and of the paint program's.
FRONT, OTHER, WHITE, RED = 0xFFC040, 0x445068, 0xFFFFFF, 0xD02020
PAINT = (1040, 180)  # where its picture begins, from window.c
WIDTH, HEIGHT = 480, 360


def is_desk(dot):
    return dot in (0x28405C, 0x34506E)


with Screen(kernel, [new_disc(folder, 'windows')]) as t:
    mouse = t.mouse

    def shows(x, y, *colours):
        return lambda: t.dots().at(x, y) in colours

    left, top = PAINT
    t.wait('the prompt', t.is_ready, 20)
    t.wait('the paint window', shows(left + 200, top + 200, WHITE), 10)
    # It opened while box 1 had the keyboard, and mustn't have taken it.
    t.obey('pc:echo mine')
    t.wait('a title of a window behind', shows(left + 300, top - 10, OTHER))

    # A click chooses a window, and typing goes there.
    mouse.click(left + 200, top - 10)
    t.wait('the title of the front one', shows(left + 300, top - 10, FRONT))
    t.type('5')
    t.wait('no keys for Panos', lambda: t.rows()[t.cursor()[0]] == '->', 1)

    # Moving it by the title. What was behind is seen again.
    mouse.drag((left + 100, top - 10), (left - 50, top + 390))
    left, top = left - 150, top + 400
    t.wait('it is in the new place', shows(left + 200, top + 200, WHITE))
    t.wait('and not in the old', lambda: is_desk(t.dots().at(1500, 260)))

    # Drawing, with the second colour. The line has a thickness of 5, from the key.
    mouse.click(left + 40, top + 14)
    mouse.drag((left + 50, top + 100), (left + 250, top + 100))
    t.wait(
        'a red line', lambda: all(t.dots().at(left + x, top + 100) == RED for x in (60, 150, 240))
    )
    t.wait('of the right thickness', shows(left + 150, top + 98, RED))
    t.wait('and no more', shows(left + 150, top + 95, WHITE))
    # The line goes on outside the window, and must stay in the picture.
    mouse.drag((left + 100, top + 200), (left - 150, top + 200))
    t.wait('a line to the edge', shows(left + 2, top + 200, RED))
    t.wait('nothing outside', lambda: t.dots().at(left - 60, top + 200) != RED)

    # Pulling the corner. The program agrees, and keeps what was drawn.
    mouse.drag((left + WIDTH - 4, top + HEIGHT - 4), (left + 300, top + 250))
    t.wait('the edge has moved', lambda: t.dots().at(left + 340, top + 270) != WHITE)
    t.wait('the line is still there', shows(left + 150, top + 100, RED))
    mouse.drag((left + 300 - 4, top + 250 - 4), (left + 356, top + 306))
    t.wait('larger again', shows(left + 340, top + 270, WHITE))
    t.wait('the line is there', shows(left + 150, top + 100, RED))

    # C clears it, and then it is closed.
    t.type('c')
    t.wait('it is clear', shows(left + 150, top + 100, WHITE))
    mouse.click(left + 360 - 8, top - 10)
    t.wait('it has stopped', lambda: t.has_stopped(5))
    mouse.click(1568, 288)  # its tile in the dock
    t.wait('it starts again', lambda: not t.has_stopped(5))
    t.wait('with a new window', shows(PAINT[0] + 200, PAINT[1] + 200, WHITE))

    # Whatever has been moved, the screen must be the same as if it were all drawn again. The
    # monitor changes each second, so that is stopped first.
    t.press('alt-4', 'alt-k', 'alt-1')
    rnd = random.Random(1)
    places = [(10, 30), (670, 30), (230, 490)]
    for _ in range(14):
        i = rnd.randrange(3)
        x, y = places[i]
        t.press(f'alt-{i + 1}')
        new = rnd.randrange(-300, 1300), rnd.randrange(20, 900)
        mouse.drag((max(x, 0) + 60, y - 10), (new[0] + max(x, 0) + 60 - x, new[1] - 10), 5)
        end = min(max(new[0] + max(x, 0) + 60 - x, 0), 1599), new[1] - 10
        places[i] = end[0] - (max(x, 0) + 60 - x), end[1] + 10
    mouse.move(800, 5)
    time.sleep(0.2)
    before = t.dots()
    t.press('f12', 'f12')
    time.sleep(0.2)
    # Panos's cursors flash, and nothing else may be different.
    found = before.differences(t.dots())
    t.wait(
        f'the same when all is drawn again, but for {found} bytes', lambda: found <= 3 * 200, 0.1
    )
    t.wait('and it is a picture of windows', lambda: before.differences(t.dots()) < 1000, 0.1)

    # All of a window's title can't leave the screen.
    t.choose(1)
    x, y = places[0]
    at = (max(x, 0) + 60, y - 10)
    mouse.drag(at, (at[0], 1023))
    # QEMU's USB mouse drops what comes before the machine has read the last 16 movements.
    t.wait('it is at the bottom', shows(at[0] + 100, 946, FRONT, OTHER))
    mouse.drag((at[0], 946), (at[0], 500))
    t.wait('it came back', shows(at[0] + 100, 500, FRONT, OTHER))
    t.obey('pc:echo the end')
t.report()
