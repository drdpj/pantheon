"""Compare as86 with GNU's assembler, on what pcc writes.   usage: assembler.py AS86 FILE.s ...

It also tries each instruction with all it can work on, and jumps of every length near the limit.
Every byte must be the same, and everything that a word or a call refers to. This runs on Linux.
"""

import collections
import concurrent.futures
import pathlib
import struct
import subprocess
import sys
import tempfile

import elf

CODE, DATA, ZERO, SHARED = 1, 2, 3, 4
WORD = 0


def read(file):
    """What an object has, in a form that doesn't depend on the order of its symbols."""
    header = struct.unpack_from('<9I', file)
    code_size, data_size, _, symbol_count, change_count = header[3:8]
    at = 36
    parts = {CODE: bytearray(file[at : at + code_size])}
    at += code_size
    parts[DATA] = bytearray(file[at : at + data_size])
    at += data_size
    symbols = [struct.unpack_from('<3I', file, at + 12 * i) for i in range(symbol_count)]
    at += 12 * symbol_count
    changes = [struct.unpack_from('<4I', file, at + 16 * i) for i in range(change_count)]
    names = file[at + 16 * change_count :]

    def place(symbol, extra):
        name, section, value = symbol
        text = names[name : names.index(b'\0', name)].decode() if name else ''
        # Where shared zeros are is only known when a program is joined.
        if section in (CODE, DATA) or (section == ZERO and not text):
            return section, value + extra
        return text, extra

    found = set()
    for section, offset, symbol, kind in changes:
        extra = 0
        if kind == WORD:
            (extra,) = struct.unpack_from('<i', parts[section], offset)
        target = place(symbols[symbol], extra)
        # GNU leaves a call to a global function to its linker, even if it is in the same file.
        known = kind != WORD and target[0] == section
        word = (target[1] - offset - 4) & 0xFFFFFFFF if known else 0
        struct.pack_into('<I', parts[section], offset, word)
        if not known:
            found.add((section, offset, kind, target))
    exported = {
        (place((n, s, v), 0), s == CODE, names[n : names.index(b'\0', n)])
        for n, s, v in symbols
        if n and s in (CODE, DATA)
    }
    return bytes(parts[CODE]), bytes(parts[DATA]), found, exported


def compare(assembler, source):
    with tempfile.TemporaryDirectory() as folder:
        theirs, ours = pathlib.Path(folder) / 'gnu.o', pathlib.Path(folder) / 'ours.o'
        gnu = subprocess.run(['as', '--32', '-o', theirs, source], capture_output=True, check=False)
        run = subprocess.run([assembler, source, '-o', ours], capture_output=True, check=False)
        if gnu.returncode:
            return None if run.returncode else 'GNU refuses it'
        if run.returncode:
            return run.stderr.decode().strip() or f'it ended with {run.returncode}'
        gnu, our = read(elf.convert(theirs.read_bytes()).file()), read(ours.read_bytes())
    for name, a, b in zip(('code', 'data', 'changes', 'symbols'), gnu, our, strict=True):
        if a != b and isinstance(a, bytes):
            at = next((i for i, (x, y) in enumerate(zip(a, b, strict=False)) if x != y), -1)
            return f'{name} at {at:X}: {a[at : at + 12].hex()} not {b[at : at + 12].hex()}'
        if a != b:
            return f'{name}: {sorted(a - b, key=str)[:3]} not {sorted(b - a, key=str)[:3]}'
    return ''


MEMORY = """(%eax) (%esp) (%ebp) (%esi) 4(%ebx) -4(%ebp) 127(%edi) 128(%ecx) -128(%ebp) -129(%ebp)
    8(%esp) 1000(%esp) (%eax,%ecx,4) (%ebp,%edi) 4(%esp,%ebx,8) (,%edx,2) table(,%edx,4) table
    table+12 table-4(%eax) 4+-12(%ebp) outside outside+8(%ecx,%eax) 0x1234 table(%esp)""".split()
REGISTERS = {
    'b': '%al %cl %dl %bl %ah %bh'.split(),
    'w': '%ax %cx %bx %si %bp'.split(),
    'l': '%eax %ecx %edx %ebx %esp %ebp %esi %edi'.split(),
}
NUMBERS = {
    'b': '$0 $1 $-1 $127 $-128 $255'.split(),
    'w': '$0 $1 $-1 $127 $128 $-128 $-129 $65535 $32767'.split(),
    'l': '$0 $1 $-1 $127 $128 $-128 $-129 $0x7fffffff $-2147483648 $table $outside+4 $030'.split(),
}


def forms():
    """Each instruction with all that it can work on."""
    for size, registers in REGISTERS.items():
        places = registers + MEMORY
        pairs = [(r, p) for r in registers for p in places]
        pairs += [(m, r) for r in registers for m in MEMORY]
        numbers = [(n, p) for n in NUMBERS[size] for p in places]
        for name in 'mov add or adc sbb and sub xor cmp'.split():
            yield from (f'{name}{size} {a}, {b}' for a, b in pairs + numbers)
        yield from (f'test{size} {a}, {b}' for a, b in pairs + numbers)
        for name in 'not neg mul div idiv imul inc dec sal shl shr sar'.split():
            yield from (f'{name}{size} {p}' for p in places)
        for name in 'sal shr sar'.split():
            yield from (
                f'{name}{size} {n}, {p}' for n in ('$1', '$2', '$31', '%cl') for p in places
            )
        if size != 'b':
            yield from (f'imul{size} {p}, {r}' for r in registers for p in places)
            yield from (
                f'imul{size} {n}, {p}, {registers[1]}' for n in NUMBERS[size] for p in places
            )
            yield from (f'push{size} {p}' for p in places + NUMBERS[size])
    whole = REGISTERS['l']
    for name, source in ('movzbl', 'b'), ('movsbl', 'b'), ('movzwl', 'w'), ('movswl', 'w'):
        yield from (f'{name} {p}, {r}' for r in whole for p in REGISTERS[source] + MEMORY)
    for name in 'movzbw', 'movsbw':
        yield from (f'{name} {p}, {r}' for r in REGISTERS['w'] for p in REGISTERS['b'] + MEMORY)
    yield from (f'leal {m}, {r}' for r in whole for m in MEMORY)
    yield from (f'popl {p}' for p in whole + MEMORY)
    for name in 'shldl', 'shrdl':
        for middle in '', '$3, ', '%cl, ':
            yield from (f'{name} {middle}%edx, {p}' for p in whole + MEMORY)
    yield from (f'{name} *{p}' for name in ('call', 'jmp') for p in whole + MEMORY)
    yield from other_forms()


def other_forms():
    """Those that work on fewer things, most of them for the x87."""
    names = 'flds fldl fldt fsts fstl fstps fstpl fstpt fild fildl fildq fistpl fistpq fldcw fnstcw'
    names += ' ' + ' '.join(
        f'f{name}{size}' for name in 'add mul sub subr div divr'.split() for size in 'sl'
    )
    yield from (f'{name} {m}' for name in names.split() for m in MEMORY)
    for name in 'fadd fmul fsub fsubr fdiv fdivr'.split():
        yield f'{name}p'
        yield from (f'{name}p %st, %st({i})' for i in range(1, 8))
    for name in 'fld', 'fstp', 'fxch':
        yield from (f'{name} %st({i})' for i in range(8))
    yield from (f'fucomip %st({i}), %st' for i in range(1, 8))
    yield from 'fxch;fchs;fucompp;fnstsw %ax;sahf;cltd;leave;ret;ret $4'.split(';')
    yield from 'rep movsl;movsb;movsw;movsl;enter $0,$0;enter $4000,$0'.split(';')
    yield from 'sub $4,%esp;add $200,%esp;test %eax,%eax'.split(';')
    yield from (f'j{c} outside' for c in 'mp a ae b be e g ge l le ne np ns nz p s z'.split())
    yield from ('call outside', 'call inside', 'call main', 'call main+4', 'jmp main')


def jumps():
    """Jumps in both directions that are nearly too far to be short, and some that change others."""
    for space in range(110, 140):
        yield from (f'back{space}:', 'jmp 1f', f'je on{space}')
        yield from (f'.space {space // 2}', f'jne back{space}', 'jmp 2f')
        yield from (f'.space {space - space // 2}', '1:', f'on{space}: jl back{space}', '2: jae 1b')


def made():
    """What isn't from pcc: a name and a source for each."""
    data = (
        '.data\n.globl shown\nshown: .long 1, table+4, outside, inside, .Lend\n.short 1, -2, 0x10\n'
    )
    data += 'table: .ascii "a\\0\\12\\"\\\\#/*", "b"\n.asciz ""\n.align 8\n.Lend: .byte 1,255,-1\n'
    data += '.section .rodata\n.align 32\n.long inside, table\n.local z\n.comm z,030,4\n.long z+4\n'
    begin = '.text\n.globl main\nmain: nothing: # a comment\ninside: ret /* and\n another */\n'
    yield 'forms', begin + '\n'.join(forms()) + '\n' + data
    yield 'jumps', begin + '\n'.join(jumps()) + '\n' + data


def main():
    assembler, sources = str(pathlib.Path(sys.argv[1]).resolve()), sys.argv[2:]
    folder = tempfile.TemporaryDirectory()
    for name, text in made():
        sources.append(f'{folder.name}/{name}.s')
        pathlib.Path(sources[-1]).write_text(text, encoding='utf8')
    with concurrent.futures.ThreadPoolExecutor(8) as pool:
        results = list(pool.map(lambda s: compare(assembler, s), sources))
    kinds = collections.Counter()
    for source, result in zip(sources, results, strict=True):
        if result:
            kinds['different'] += 1
            print(f'{pathlib.Path(source).name}: {result}')
    print(f'{len(results)} files, {kinds["different"]} differ')
    sys.exit(kinds['different'] != 0)


if __name__ == '__main__':
    main()
