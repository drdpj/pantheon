"""Files that are open in another box.   usage: open_files.py KERNEL FOLDER

A box can read them, but not change them, until the other box closes them or ends. Panos reads a file
of up to 2 KB whole, and closes it at once. So the one here is larger.
"""

import concurrent.futures
import pathlib
import sys

from screen import PI, Screen, disc_with

kernel, folder = sys.argv[1], pathlib.Path(sys.argv[2]).resolve()
MEGABYTE = 1024 * 1024
# Opens a file, and waits for Return before it closes that.
HOLD = b"""#include "stdio-h"
main(count, arguments)
int count;
char **arguments;
{
    FILE *file = fopen(arguments[1], arguments[2]);

    if (file == 0) {
        printf("cannot open\\n");
        return 0;
    }
    printf("open\\n");
    getchar();
    fclose(file);
    printf("closed\\n");
}
"""

LARGE = b'another line\n' * 200 + b'the first text\n'

IN_USE = 'In use elsewhere'


def drives_for(name):
    """Each machine has discs of its own. On a PC the second is for Pantheon's own filing system."""
    files = {'hold.c': HOLD, 'large.txt': LARGE}
    if PI:
        files['pantheon.pfs'] = bytes(8 * MEGABYTE)
        return [disc_with(folder, name, files)], 5
    own = folder / f'{name}-own.img'
    own.write_bytes(bytes(8 * MEGABYTE))
    return [disc_with(folder, name, files), f'file={own.as_posix()},format=raw'], 1


def try_place(place):
    """Test one filing system. Return how many checks there were, and how many failed."""
    drives, number = drives_for(f'open-{place.partition(":")[0]}')
    with Screen(kernel, drives) as t:

        def obey(box, command, *texts):
            """Obey a command in a box, which must then show these."""
            t.choose(box)
            t.obey('pc:vdu 12')
            t.obey(command)
            t.wait(f'{command}: {texts}', lambda: all(t.shows(text)() for text in texts))

        def reads(box, name, text):
            """Show a file in a box. One without a line end has the prompt after it."""
            t.choose(box)
            t.obey('pc:vdu 12')
            t.type(f'pc:cat {name}\n')
            t.wait(
                f'{name} is {text}',
                lambda: t.shows(text)() and t.rows()[t.cursor()[0]].endswith('->'),
            )

        def hold(box, name, mode, answer='open'):
            """Have a box open a file, and keep it open."""
            t.choose(box)
            t.obey('pc:vdu 12')
            t.type(f'host:$.hold {name} {mode}\n')
            t.wait(f'{name}: {answer}', lambda: answer in t.rows())

        def let_go(box):
            t.choose(box)
            t.press('ret')
            t.wait('it is closed', lambda: t.shows('closed')() and t.is_ready())

        for box in 1, 2:
            t.choose(box)
            t.wait('the prompt', t.is_ready, 20)
            t.obey('.swd host:$')
        t.choose(1)
        t.obey('cc hold', 40)
        t.obey('link hold c,pas', 40)
        t.obey(f'pc:format {number} yes')
        name = f'{place}.Work.held-txt'
        t.choose(2)
        t.obey(f'pc:mkdir {place}.Work')
        t.obey(f'pc:copy large-txt {name}')
        t.obey(f'pc:save {place}.Work.other-txt other')
        hold(1, name, 'r')
        reads(2, f'{name}', 'the first text')
        obey(2, f'pc:save {name} changed', IN_USE)
        obey(2, f'pc:append {name} changed', IN_USE)
        obey(2, f'pc:delete {name.replace("held", "HELD")}', IN_USE)
        obey(2, f'pc:rename {name} {place}.Work.new-txt', IN_USE)
        obey(2, f'pc:rename {place}.Work {place}.Play', IN_USE)
        # Only that file: the others are free.
        obey(2, f'pc:save {place}.Work.other-txt changed other')
        reads(2, f'{place}.Work.other-txt', 'changed other')
        hold(2, name, 'r')
        let_go(2)
        hold(2, name, 'a', 'cannot open')
        let_go(1)
        obey(2, f'pc:save {name} the second text')
        reads(2, f'{name}', 'the second text')
        # It is the same if the other is writing.
        hold(1, name, 'a')
        reads(2, f'{name}', 'the second text')
        obey(2, f'pc:save {name} changed', IN_USE)
        if place == 'pfs:$':
            obey(2, f'pc:format {number} yes', 'Another box has a file open')
        # A small one is closed already.
        let_go(1)
        obey(2, f'pc:save {name} the third text')
        hold(1, name, 'r')
        obey(2, f'pc:save {name} the last text')
        reads(2, name, 'the last text')
        let_go(1)
        # A box that is stopped has nothing open.
        hold(1, name, 'a')
        obey(2, f'pc:save {name} changed', IN_USE)
        t.choose(1)
        t.press('alt-k')
        t.wait('it has stopped', lambda: t.has_stopped(1))
        obey(2, f'pc:delete {name}')
        reads(2, f'{name}', 'not found')
        t.choose(1)
        t.press('ret')
        t.wait('the prompt', t.is_ready, 20)
        t.obey('.swd host:$')
        return t.checks, t.bad


with concurrent.futures.ThreadPoolExecutor() as pool:
    results = list(pool.map(try_place, ('pfs:$', 'host:$', 'adfs::0.$')))
checks, bad = (sum(column) for column in zip(*results, strict=True))
print(checks, 'checks,', bad, 'failed')
sys.exit(bool(bad))
