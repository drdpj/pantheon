"""Keep in step with Robert Smallshire's pcc, its library, his assembler and his linker.

usage: sync.py          say what is new there
       sync.py --take   use the newest of all, if everything still works

versions.txt has the versions that build.sh uses. With --take this changes it, builds, compares random
programs with GCC, and runs the tests of
programs in Pantheon, which must be built. If anything fails,
versions.txt is put back.
"""

import pathlib
import subprocess
import sys

HERE = pathlib.Path(__file__).resolve().parent
VERSIONS = HERE / 'versions.txt'
TOOLS = HERE.parent.parent / 'tools'
PROGRAMS = '../build/pcc/programs'
CHECKS = (
    f'sh pcc/build.sh ../build/pcc && COUNT=60 sh tests/pcc_programs.sh ../build/pcc {PROGRAMS}'
)
KERNEL = '../build/pantheon/usual/pantheon.bin'


def git(name, *arguments):
    command = ['git', '-C', str(TOOLS / name), *arguments]
    return subprocess.run(command, check=True, capture_output=True, encoding='utf8').stdout.strip()


def write(versions):
    text = ''.join(f'{name} {version}\n' for name, version in versions.items())
    VERSIONS.write_text(text, encoding='utf8', newline='\n')


def news(name, version):
    """Say what has changed since our version, and return the newest."""
    git(name, 'fetch', '--quiet')
    newest = git(name, 'rev-parse', 'origin/HEAD')
    changes = git(
        name, 'log', '--no-merges', '--format=  %ad %s', '--date=short', f'{version}..{newest}'
    )
    print(f'{name}:', 'nothing new' if newest == version else f'new since {version[:8]}')
    if changes:
        print(changes)
    return newest


def works():
    checks = ['sh', '-c', CHECKS]
    if sys.platform == 'win32':
        checks = ['wsl', '-d', 'Ubuntu', *checks]
    commands = [checks]
    for test in 'pcc', 'toolchain':
        commands.append([sys.executable, f'tests/{test}.py', KERNEL, '../build/pantheon', PROGRAMS])
    return all(
        subprocess.run(command, cwd=HERE.parent, check=False).returncode == 0
        for command in commands
    )


def main():
    ours = dict(line.split() for line in VERSIONS.read_text(encoding='utf8').splitlines())
    newest = {name: news(name, version) for name, version in ours.items()}
    if newest == ours or '--take' not in sys.argv:
        return
    write(newest)
    if works():
        print('sync: taken. Now commit versions.txt')
    else:
        write(ours)
        sys.exit('sync: something failed, so versions.txt is as it was. Build again to go back')


if __name__ == '__main__':
    main()
