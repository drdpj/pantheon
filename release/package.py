"""Make the zip files of a release.   usage: package.py BUILD_FOLDER

BUILD_FOLDER is what build.py made for every machine, after pcc/build.sh had made the compiler. The files go to its folder
"release". tests/release.py tries them.
"""

import pathlib
import sys
import zipfile

HERE = pathlib.Path(__file__).resolve().parent
ROOT = HERE.parent
sys.path.insert(0, str(ROOT))
import build

OWN_DISC = 16 << 20  # what "pc:format" makes a disc of Pantheon's own


def documents():
    """What is in every one: how to begin, the guide, and whose everything is."""
    files = {
        'QUICKSTART.md': HERE / 'QUICKSTART.md',
        'pantheon-guide.pdf': ROOT / 'docs/pantheon-guide.pdf',
        'LICENSE': ROOT / 'LICENSE',
        'NOTICE.md': ROOT / 'NOTICE.md',
        **{f'licences/{p.name}': p for p in (ROOT / 'licences').iterdir()},
    }
    return {name: path.read_bytes() for name, path in files.items()}


def for_pc(output):
    return {
        'start.cmd': (HERE / 'start.cmd').read_bytes().replace(b'\r', b'').replace(b'\n', b'\r\n'),
        'start.sh': (HERE / 'start.sh').read_bytes().replace(b'\r', b''),
        'pantheon.bin': (output / 'usual/pantheon.bin').read_bytes(),
        'panos.dat': (build.PORT / 'discs/panos-1.40.dat').read_bytes(),
        'work.img': (output / 'examples.img').read_bytes(),
        'own.img': bytes(OWN_DISC),
        'pcc.img': (output / 'pcc.img').read_bytes(),
    }


def for_pi(output):
    """Everything here goes on a card."""
    kernels = {p.name: p.read_bytes() for p in (output / 'card').iterdir()}
    return {**build.card_files(output), **kernels}


def write(path, files):
    with zipfile.ZipFile(path, 'w', zipfile.ZIP_DEFLATED, compresslevel=9) as z:
        for name, contents in sorted(files.items()):
            # The folder is there so that nothing is unpacked among other files.
            z.writestr(f'{path.stem}/{name}', contents)
    print(path.name, f'{path.stat().st_size / 1e6:.1f} MB,', len(files), 'files')


def main():
    if len(sys.argv) != 2:
        sys.exit(__doc__)
    output = pathlib.Path(sys.argv[1]).resolve()
    for box in 'box', 'box-arm', 'box-a64':
        if not build.pcc_files(output, box):
            sys.exit(f'package: there is no {box}. Run pcc/build.sh, and then build.py')
    folder = output / 'release'
    folder.mkdir(exist_ok=True)
    write(folder / 'pantheon-pc.zip', {**documents(), **for_pc(output)})
    write(folder / 'pantheon-raspberry-pi.zip', {**documents(), **for_pi(output)})


if __name__ == '__main__':
    main()
