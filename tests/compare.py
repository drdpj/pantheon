"""Compare what pcc and GCC make of the same C programs.   usage: compare.py TOOLS RANDOM_C [COUNT [FIRST]]

TOOLS is what pcc/build.sh made. RANDOM_C is tests/random-c.py from panos-pcc-ns32k, which writes programs with nothing in them
that C leaves open. Any other .c files beside it in pandora/ are compared too.

This runs on Linux, without Panos: each program gets a few lines that let it write. So it only tests the compiler, but it can do
hundreds of programs in a minute. It needs gcc, which can make 32-bit programs without a library.
"""

import concurrent.futures
import pathlib
import subprocess
import sys
import tempfile

tools, generator = pathlib.Path(sys.argv[1]), pathlib.Path(sys.argv[2])
count = int(sys.argv[3]) if len(sys.argv) > 3 else 200
first = int(sys.argv[4]) if len(sys.argv) > 4 else 1
WAYS = [
    '-xuchar -xtemps -xdeljumps -xinline',  # as pcc.py has it
    '-xuchar',
]
SYSTEM = r"""
static int call(int n, int a, int b, int c)
{ int r; __asm__ volatile("int $0x80" : "=a"(r) : "a"(n), "b"(a), "c"(b), "d"(c) : "memory"); return r; }
static char out[65536]; static int used;
static void flush(void) { call(4, 1, (int) out, used); used = 0; }
int putchar(int c) { out[used++] = c; if (used == sizeof out) flush(); return c; }
void *memcpy(void *t, const void *f, unsigned n) { char *a = t; const char *b = f; while (n--) *a++ = *b++; return t; }
void *memset(void *t, int c, unsigned n) { char *a = t; while (n--) *a++ = c; return t; }
unsigned long long __udivdi3(unsigned long long, unsigned long long);
long long __divdi3(long long, long long);
unsigned long long __udivmoddi4(unsigned long long a, unsigned long long b, unsigned long long *rest)
{ unsigned long long q = __udivdi3(a, b); *rest = a - q * b; return q; }
long long __divmoddi4(long long a, long long b, long long *rest)
{ long long q = __divdi3(a, b); *rest = a - q * b; return q; }
int main(void);
void begin(void) { int r = main(); flush(); call(1, r, 0, 0); }
__asm__(".globl _start\n_start: andl $-16, %esp\n call begin\n");
"""
GCC = '-m32 -w -fwrapv -funsigned-char -fno-pic -ffreestanding -fno-builtin -fno-stack-protector -std=gnu99'.split()
LINK = '-m32 -nostdlib -static -no-pie'.split()


def run(command, cwd=None):
    """Run something. If it takes too long, that is a failure like any other."""
    command = [str(c) for c in command]
    try:
        return subprocess.run(command, capture_output=True, timeout=5, check=False, cwd=cwd)
    except subprocess.TimeoutExpired:
        return subprocess.CompletedProcess(command, 124, b'', b'it never ends')


def outcome(objects, folder, name):
    """Link and run a program, and return what it wrote and how it ended."""
    program = folder / name
    linked = run(['gcc', *LINK, '-o', program, *folder.parent.glob('system*.o'), *objects])
    if linked.returncode:
        return 'link: ' + linked.stderr.decode()[-200:]
    ended = run([program])
    return ended.stdout, ended.returncode


def with_pcc(source, folder, includes, way):
    stem = folder / 'pcc'
    names = ['-D__i386__=1', '-D__PCC__=1', *includes]
    for command in (
        [tools / 'cpp', *names, '-S', tools / 'include', source, f'{stem}.i'],
        [tools / 'ccom', *way.split(), f'{stem}.i', f'{stem}.s'],
        ['as', '--32', '-o', f'{stem}.o', f'{stem}.s'],
    ):
        done = run(command)
        if done.returncode:
            return 'failed: ' + (done.stdout + done.stderr).decode()[:200]
    return outcome([f'{stem}.o'], folder, 'by-pcc')


def compare(work, source):
    """Return what is different, or None if GCC can't make this program either."""
    folder = pathlib.Path(tempfile.mkdtemp(dir=work))
    includes = [f'-I{work}', f'-I{generator.parent / "pandora"}']
    built = run(['gcc', '-O1', *GCC, *includes, '-c', '-o', folder / 'gcc.o', source])
    if built.returncode:
        return None  # it is only for the 32016
    want = outcome([folder / 'gcc.o'], folder, 'by-gcc')
    if not isinstance(want, tuple) or not want[0]:
        return None
    found = []
    for way in WAYS:
        got = with_pcc(source, folder, includes, way)
        if got != want:
            found.append(f'{source.name} with {way}: {got if isinstance(got, str) else "DIFFERS"}')
    return found


def find_sources(work):
    """Return the programs that are there, and write the random ones."""
    # NaNs in constants aren't right yet: docs/pcc.md.
    sources = [s for s in (generator.parent / 'pandora').glob('*.c') if s.name != 'ieee.c']
    sources.append(pathlib.Path(__file__).resolve().parent / 'c/faults.c')
    for seed in range(first, first + count):
        source = work / f'random{seed}.c'
        longs = ['longs'] if seed % 2 else []
        source.write_bytes(run([sys.executable, generator, seed, *longs]).stdout)
        sources.append(source)
    return sources


def main():
    with tempfile.TemporaryDirectory() as name:
        work = pathlib.Path(name)
        (work / 'system.c').write_text(SYSTEM)
        # Nothing here has the headers of a library.
        (work / 'stdio.h').write_text('int putchar(int);\n')
        # Ubuntu's GCC hasn't its own arithmetic with 64 bits for 32-bit programs.
        library = generator.parent.parent / 'lib'
        parts = [work / 'system.c', library / 'longlong.c', library / 'longflt.c']
        for number, part in enumerate(parts):
            built = run(['gcc', '-O1', *GCC, '-c', '-o', work / f'system{number}.o', part])
            if built.returncode:
                sys.exit(built.stderr.decode())
        sources = find_sources(work)
        with concurrent.futures.ThreadPoolExecutor(10) as pool:
            results = [r for r in pool.map(lambda s: compare(work, s), sources) if r is not None]
        found = [f for one in results for f in one]
        for f in found:
            print(f)
        print(f'{len(results)} of {len(sources)} programs compared, {len(found)} differences')
        # A few are only for the 32016. If more can't be compared, something is wrong here.
        sys.exit(bool(found) or len(results) < 0.9 * len(sources))


if __name__ == '__main__':
    main()
