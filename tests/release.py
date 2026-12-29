"""Try the zip files of a release, as somebody who has just got them would.   usage: release.py BUILD_FOLDER

release/package.py makes them. One machine is a PC with the discs from its file, and the others are a Pi 3 and a Pi Zero with
all of the other file on a card.
"""

import os
import pathlib
import re
import subprocess
import sys
import tempfile
import zipfile

MACHINES = {'pc': '', 'pi64': 'raspi3b', 'pi32': 'raspi0'}
OWN_DISC = {'pc': 2, 'pi64': 5, 'pi32': 5}


def unpack(output, name, folder):
    with zipfile.ZipFile(output / 'release' / f'{name}.zip') as z:
        z.extractall(folder)
    return pathlib.Path(folder) / name


def drives_of_pc(place):
    """What start.sh has, and start.cmd must have the same."""
    commands = [(place / name).read_text() for name in ('start.sh', 'start.cmd')]
    first, second = (re.findall(r'-drive (\S+)', c) for c in commands)
    assert first == second
    return [d.replace('file=', f'file={place.as_posix()}/') for d in first]


def drives_of_pi(place):
    from screen import blank

    files = {
        p.relative_to(place).as_posix(): p.read_bytes() for p in place.rglob('*') if p.is_file()
    }
    card = blank.fat16_with(files, clusters=31000, root_sectors=32, size=4)
    image = place.parent / 'card.img'
    image.write_bytes(card.ljust(1 << (len(card) - 1).bit_length(), b'\0'))
    return [f'file={image.as_posix()},format=raw,if=sd']


def try_machine(machine, output):
    # The machine must be known before this is brought in.
    from screen import Screen

    is_pc = machine == 'pc'
    built = output / ('' if is_pc else machine) / 'usual/pantheon.bin'
    with tempfile.TemporaryDirectory(ignore_cleanup_errors=True) as folder:
        place = unpack(output, 'pantheon-pc' if is_pc else 'pantheon-raspberry-pi', folder)
        kernel = {'pc': 'pantheon.bin', 'pi64': 'kernel8.img', 'pi32': 'kernel.img'}[machine]
        # The symbols are only beside the one that was built.
        assert (place / kernel).read_bytes() == built.read_bytes()
        drives = drives_of_pc(place) if is_pc else drives_of_pi(place)
        with Screen(str(built), drives, words='') as t:
            t.wait('the prompt', t.is_ready, 40)
            t.obey('.swd host:$')
            t.obey('pcc hello.c', 60)
            t.obey('cat')
            t.wait('the program', t.shows('hello-rif'))
            t.obey(f'pc:format {OWN_DISC[machine]} yes', 40)
            t.obey('.swd pfs:$')
            t.obey('cat adfs::0.$ -output note-t')
            t.obey('pc:vdu 12')
            t.obey('pc:type note-t')
            t.wait('the new disc', t.shows('PanosDemos'))
            t.obey('.swd adfs::0.$.PanosTests')
            t.obey('cat')
            t.wait("Acorn's disc", t.shows('cWorld-c'))
            print(machine, 'has', t.bad, 'failed')
            return bool(t.bad)


def main():
    output = pathlib.Path(sys.argv[1]).resolve()
    if len(sys.argv) > 2:
        sys.exit(try_machine(sys.argv[2], output))
    bad = False
    for machine, pi in MACHINES.items():
        environment = {k: v for k, v in os.environ.items() if k != 'PI'} | (
            {'PI': pi} if pi else {}
        )
        command = [sys.executable, __file__, str(output), machine]
        bad |= subprocess.run(command, env=environment, check=False).returncode != 0
    sys.exit(bad)


if __name__ == '__main__':
    main()
