"""Moves QEMU's mouse, for the tests. QEMU's monitor can only say how far to move, so this uses its other port."""

import json
import socket
import time

SCREEN = (1600, 1024)
PLACES = 0x8000  # across the screen, and also down


class Mouse:
    """Places are in dots on the screen."""

    def __init__(self):
        with socket.socket() as s:
            s.bind(('127.0.0.1', 0))
            self.port = s.getsockname()[1]
        self.options = ['-qmp', f'tcp:127.0.0.1:{self.port},server,nowait']

    def connect(self):
        self.file = socket.create_connection(('127.0.0.1', self.port)).makefile('rw')
        self.file.readline()
        self.ask('qmp_capabilities')

    def ask(self, command, **arguments):
        print(json.dumps({'execute': command, 'arguments': arguments}), file=self.file, flush=True)
        while True:
            answer = json.loads(self.file.readline())
            if 'event' not in answer:
                assert 'return' in answer, answer
                return

    def send(self, *events):
        self.ask('input-send-event', events=events)
        time.sleep(0.03)  # a program must be able to see each

    @staticmethod
    def value(place, size):
        """A real pointer never leaves the screen, and QEMU makes nonsense of a place that has."""
        return (min(max(place, 0), size - 1) * PLACES + PLACES // 2) // size

    def move(self, x, y):
        self.send(
            *(
                {
                    'type': 'abs',
                    'data': {'axis': axis, 'value': self.value(place, size)},
                }
                for axis, place, size in zip('xy', (x, y), SCREEN, strict=True)
            )
        )

    def button(self, down, button='left'):
        self.send({'type': 'btn', 'data': {'down': down, 'button': button}})

    def click(self, x, y):
        self.move(x, y)
        self.button(True)
        self.button(False)

    def drag(self, start, end, steps=6):
        """Press at one place, and let go at another."""
        self.move(*start)
        self.button(True)
        for i in range(1, steps + 1):
            self.move(*(a + (b - a) * i // steps for a, b in zip(start, end, strict=True)))
        self.button(False)
