"""Turn an object file from GNU's assembler (ELF, for i386) into a native program for Panos.

decompile/native/object.h describes what comes out. assembler.py compares as86 with this.
"""

import struct

MAGIC, VERSION, X86 = 0x54414E50, 1, 1
NONE, CODE, DATA, ZERO = range(4)  # the sections of our own format
CHANGE_WORD, CHANGE_CALL = 0, 1
AFTER = 4  # a distance is from the byte after the word that has it

# From the ELF specification.
SHT_PROGBITS, SHT_NOBITS, SHT_REL = 1, 8, 9
SHF_WRITE, SHF_ALLOC, SHF_CODE = 1, 2, 4
SHN_UNDEFINED, SHN_ABSOLUTE, SHN_COMMON = 0, 0xFFF1, 0xFFF2
R_ADDRESS, R_DISTANCE, R_CALL = 1, 2, 4
EM_386 = 3


class Refused(Exception):
    """The object file has something that has no place in ours."""


class Object:
    """The parts of an ELF file."""

    def __init__(self, data):
        self.data = data
        if data[:6] != b'\x7fELF\1\1' or self.unpack('<H', 18)[0] != EM_386:
            raise Refused("it isn't an object file for i386")
        (table,), (size, count, names) = self.unpack('<I', 32), self.unpack('<HHH', 46)
        fields = 'name type flags address offset size link info align entry'.split()
        self.sections = [
            dict(zip(fields, self.unpack('<10I', table + i * size), strict=True))
            for i in range(count)
        ]
        for s in self.sections:
            s['name'] = self.text(self.sections[names]['offset'] + s['name'])

    def unpack(self, form, at):
        return struct.unpack_from(form, self.data, at)

    def text(self, at):
        return self.data[at : self.data.index(b'\0', at)].decode()

    def symbols(self):
        table = next(s for s in self.sections if s['name'] == '.symtab')
        names = self.sections[table['link']]['offset']
        for at in range(table['offset'], table['offset'] + table['size'], 16):
            name, value, size, info, _, section = self.unpack('<IIIBBH', at)
            yield self.text(names + name), value, size, info >> 4, section


def kind_of(section):
    """Which of our sections this goes in, or NONE if a program doesn't need it."""
    if not section['flags'] & SHF_ALLOC or section['name'].startswith(('.eh_frame', '.note')):
        return NONE
    if section['type'] == SHT_NOBITS:
        return ZERO
    if section['type'] != SHT_PROGBITS:
        return NONE
    return CODE if section['flags'] & SHF_CODE else DATA


class Program:
    def __init__(self, elf):
        self.elf = elf
        self.parts = {CODE: bytearray(), DATA: bytearray()}
        self.zeros = 0
        self.symbols, self.changes, self.names = [], [], bytearray(b'\0')
        self.places = {}  # of each ELF section: our section, and where it begins there
        for number, section in enumerate(elf.sections):
            if kind_of(section) != NONE:
                self.place(number, section, kind_of(section))
        self.add_symbols()
        for section in elf.sections:
            if section['type'] == SHT_REL and section['info'] in self.places:
                self.add_changes(section)

    def reserve(self, size, align):
        self.zeros += -self.zeros % max(align, 1)
        start = self.zeros
        self.zeros += size
        return start

    def place(self, number, section, kind):
        if kind == ZERO:
            self.places[number] = kind, self.reserve(section['size'], section['align'])
            return
        part = self.parts[kind]
        part += bytes(-len(part) % max(section['align'], 1))
        self.places[number] = kind, len(part)
        part += self.elf.data[section['offset'] : section['offset'] + section['size']]

    def add_symbol(self, name, kind, value):
        at = 0
        if name:
            at = len(self.names)
            self.names += name.encode() + b'\0'
        self.symbols.append((at, kind, value))

    def add_symbols(self):
        for name, value, size, binding, section in self.elf.symbols():
            shown = name if binding else ''  # only this file can use the others
            if section == SHN_COMMON:  # then "value" is what it must be aligned to
                self.add_symbol(shown, ZERO, self.reserve(size, value))
            elif section in self.places:
                kind, start = self.places[section]
                self.add_symbol(shown, kind, start + value)
            elif section in (SHN_UNDEFINED, SHN_ABSOLUTE) or not shown:
                self.add_symbol(shown, NONE, 0)
            else:
                raise Refused(f'{name} is in a section that is left out')

    def add_changes(self, table):
        kind, start = self.places[table['info']]
        part = self.parts[kind]
        for at in range(table['offset'], table['offset'] + table['size'], 8):
            offset, info = self.elf.unpack('<II', at)
            symbol, change = info >> 8, info & 255
            offset += start
            if change == R_ADDRESS:  # what is added to the address is in the word already
                self.changes.append((kind, offset, symbol, CHANGE_WORD))
            elif change in (R_DISTANCE, R_CALL):
                (extra,) = struct.unpack_from('<i', part, offset)
                self.changes.append((kind, offset, self.near(symbol, extra + AFTER), CHANGE_CALL))
            else:
                raise Refused(f'it needs a change of kind {change}')

    def near(self, symbol, distance):
        """A symbol some way from another, as ours has nowhere to keep a distance for a call."""
        if distance == 0:
            return symbol
        _, kind, value = self.symbols[symbol]
        if kind == NONE:
            raise Refused('it calls a place inside something in another file')
        self.symbols.append((0, kind, value + distance))
        return len(self.symbols) - 1

    def file(self):
        code, data = (bytes(p) + bytes(-len(p) % 8) for p in self.parts.values())
        header = (len(code), len(data), self.zeros + -self.zeros % 8, len(self.symbols))
        header += (len(self.changes), len(self.names))
        out = struct.pack('<9I', MAGIC, VERSION, X86, *header) + code + data
        out += b''.join(struct.pack('<3I', *s) for s in self.symbols)
        out += b''.join(struct.pack('<4I', *c) for c in self.changes)
        return out + bytes(self.names)

    def missing(self):
        """The names that Panos must have when the program is loaded."""
        used = {self.symbols[c[2]] for c in self.changes}
        return sorted(
            self.names[at : self.names.index(0, at)].decode()
            for at, kind, _ in used
            if kind == NONE and at
        )


def convert(data):
    return Program(Object(data))
