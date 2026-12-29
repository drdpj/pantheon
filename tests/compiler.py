"""The command "pcc" in a box.   usage: compiler.py KERNEL FOLDER PCC

PCC is the folder that pcc/build.sh made. self.py has pcc compile itself. This is about the command:
its options, what it leaves behind, and what it says when something is wrong.
"""

import pathlib
import sys

from screen import HERE, Screen, disc_with, pcc_files, read_file

kernel, folder, pcc = sys.argv[1], pathlib.Path(sys.argv[2]), sys.argv[3]

MAIN = b"""#include <stdio.h>
#include "twice.h"
int main(int count, char **arguments)
{
    for (int i = 1; i < count; i++) {
        printf("%s ", arguments[i]);
    }
    printf("%d\\n", twice(WANTED));
}
"""
modern = (HERE / 'c/modern.c').read_bytes()
files = {
    'main.c': MAIN,
    'part/twice.h': b'int twice(int);\n',
    'twice.c': b'int twice(int n) { return 2 * n; }\n',
    'modern.c': modern,
    'wrong.c': b'int main(void)\n{\n    return what;\n}\n',
    'nothing.c': b'int f(void);\nint main(void)\n{\n    return f();\n}\n',
    'twice.rif': b'?',
}
image = folder / 'compiler.img'

with Screen(kernel, [disc_with(folder, 'compiler', {**files, **pcc_files(pcc)})]) as t:

    def check(what, command, *texts):
        """Obey a command on an empty screen. It must write these."""
        t.obey('pc:vdu 12')
        t.obey(command, 40)
        t.wait(what, lambda: all(t.shows(text)() for text in texts))

    def left():
        """The names on the disc, but for those that were there."""
        found = {name for name in NAMES if read_file(image, name)}
        return ' '.join(sorted(found))

    NAMES = [f'{a}.{b}' for a in ('main', 'twice', 'both', 'modern', 'wrong', 'nothing')
             for b in ('i', 's', 'o', 'rif')]  # fmt: skip

    def leaves(what, names):
        t.wait(what, lambda: left() == names)

    t.wait('the prompt', t.is_ready, 20)
    t.obey('.swd host:$')
    check('without a file it helps', 'pcc', 'For example: pcc hello.c')
    check('+S', 'pcc twice.c +S')
    leaves('+S leaves the assembly language', 'twice.rif twice.s')
    check('+c', 'pcc twice.s +c')
    leaves('+c leaves the object', 'twice.o twice.rif twice.s')
    check('two files', 'pcc main.c twice.o +DWANTED=21 +Ihost:$.part +o both.rif')
    leaves('only the program is new', 'both.rif twice.o twice.rif twice.s')
    check('the program runs', 'both hello there', 'hello there 42')
    # C99 has a main without a return give 0, and Panos would say if it were anything else.
    t.wait('the result is 0', lambda: not t.shows('+++')())
    check('no extension is C', 'pcc modern')
    expected = (HERE / 'c/modern.expected').read_text().splitlines()
    check('C99', 'modern', *expected[-2:])
    check('a mistake', 'pcc wrong.c', 'line 3', 'what')
    # The linker leaves a name that it doesn't know for Panos to find when the program starts.
    check('a procedure is missing', 'pcc nothing.c')
    check('Panos says which', 'nothing', "isn't in it: f")
    check('no such file', 'pcc missing.c', 'there is no file missing-c')
    check('not C', 'pcc twice.rif', "isn't C")
    check('an option that it lacks', 'pcc +Z twice.c', 'what is this? +Z')
    leaves('a mistake leaves nothing', 'both.rif modern.rif nothing.rif twice.o twice.rif twice.s')
    bad = t.bad
image.unlink()
print(t.checks, 'checks,', bad, 'failed')
sys.exit(bool(bad))
