"""Programs in two boxes must be able to talk through "pipe:".   usage: pipes.py KERNEL FOLDER"""

import sys
import time

from screen import Screen, disc_with

kernel, folder = sys.argv[1:3]
# One writes far more than a pipe holds, and the other adds up what comes through.
LINES = 6000
drive = disc_with(
    folder,
    'pipes',
    {
        'writer.c': b'main() { int i; for (i = 0; i < %d; i++) printf("line %%d\\n", i); }\n'
        % LINES,
        'hold.c': b'main() { printf("held"); getchar(); }\n',
        'reader.c': b"""main() { int c, n, s; n = s = 0;
while ((c = getchar()) != -1) { n++; s = (s * 31 + c) %% 1000003; }
printf("%d bytes, sum %d\\n", n, s); }
""".replace(b'%%', b'%'),
    },
)


def expected():
    text = b''.join(b'line %d\n' % i for i in range(LINES))
    total = 0
    for c in text:
        total = (total * 31 + c) % 1000003
    return f'{len(text)} bytes, sum {total}'


with Screen(kernel, [drive]) as t:
    for box in 1, 2:
        t.choose(box)
        t.wait('the prompt', t.is_ready, 20)
        t.obey('.swd adfs::0.$.PanosTests')

    def both(writer, reader, reader_first):
        """Run one command in box 1 and the other in box 2. End with box 2 in front."""
        for box, command in (
            [(2, reader), (1, writer)] if reader_first else [(1, writer), (2, reader)]
        ):
            t.choose(box)
            t.obey('pc:vdu 12')
            t.type(command + '\n')
        for box in 1, 2:
            t.choose(box)
            t.wait(f'the end of {writer} and {reader}', t.is_ready, 15)

    # Acorn's own programs, which know nothing about pipes. Capitals don't matter in the name.
    for first in True, False:
        both('pworld -output pipe:one', 'pc:type pipe:ONE', first)
        t.wait('a line comes through', t.last('-> pc:type pipe:ONE', 'Hello Pascal world', '->'))
    both('cat -output pipe:one', 'pc:type pipe:one', True)
    t.wait('many lines', t.shows('pworld-rif'))

    # The writer has to wait for the reader many times.
    for box, name in (1, 'writer'), (2, 'reader'), (2, 'hold'):
        t.choose(box)
        t.obey('.swd host:$')
        t.obey(f'cc {name}')
        t.obey(f'link {name} c,pas')
    for first in True, False:
        both('writer -output pipe:two', 'reader -input pipe:two', first)
        t.wait('all of it comes through', t.shows(expected()))

    # Each end can be open only once.
    t.choose(1)
    t.type('pc:type pipe:three\n')
    t.choose(2)
    t.obey('pc:vdu 12')
    t.obey('pc:type pipe:three')
    t.wait('a second reader', t.shows('already open'))
    # Escape ends a program that waits, and gives back its end.
    t.choose(1)
    t.press('esc')
    t.wait('Escape', t.is_ready)
    t.obey('pc:vdu 12')
    t.type('pc:type pipe:three\n')
    t.wait('it waits', lambda: not t.is_ready())
    # When the writer's box stops, the reader is told that this is the end.
    t.press('esc')
    t.wait('Escape again', t.is_ready)
    t.obey('pc:vdu 12')
    t.type('reader -input pipe:four\n')
    t.choose(2)
    t.type('hold -output pipe:four\n')
    t.wait('both wait', lambda: not t.is_ready())
    time.sleep(1)
    t.press('alt-k')
    t.choose(1)
    t.wait('the end', t.shows('bytes, sum'))
    t.obey('pc:type pipe:')
    t.wait('a pipe with no name', t.shows('16_'))
t.report()
