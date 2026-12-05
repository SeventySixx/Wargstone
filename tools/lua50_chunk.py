"""Lettore di bytecode Lua 5.0 (little endian, int/size_t/istruzione 4 byte, lua_Number float).

Serve a verificare in modo indipendente l'output di un decompilatore.
"""
import struct
from dataclasses import dataclass, field

HEADER = b"\x1bLua\x50\x01\x04\x04\x04\x06\x08\x09\x09\x04"


@dataclass
class Prototype:
    source: str
    strings: list = field(default_factory=list)
    numbers: list = field(default_factory=list)
    lines: int = 0
    locals: list = field(default_factory=list)
    children: list = field(default_factory=list)

    def walk(self):
        yield self
        for child in self.children:
            yield from child.walk()


class Reader:
    def __init__(self, data):
        self.data, self.position = data, 0

    def take(self, count):
        chunk = self.data[self.position:self.position + count]
        if len(chunk) != count:
            raise ValueError("bytecode troncato")
        self.position += count
        return chunk

    def integer(self):
        return struct.unpack("<I", self.take(4))[0]

    def string(self):
        size = self.integer()
        return self.take(size)[:-1].decode("latin-1") if size else ""


def read_function(reader):
    proto = Prototype(reader.string())
    reader.integer()  # riga di definizione
    reader.take(4)    # upvalue, parametri, vararg, dimensione dello stack
    proto.lines = reader.integer()
    reader.take(4 * proto.lines)
    for _ in range(reader.integer()):
        proto.locals.append(reader.string())
        reader.take(8)
    for _ in range(reader.integer()):
        reader.string()
    for _ in range(reader.integer()):
        kind = reader.take(1)[0]
        if kind == 3:
            proto.numbers.append(struct.unpack("<f", reader.take(4))[0])
        elif kind == 4:
            proto.strings.append(reader.string())
        elif kind != 0:
            raise ValueError(f"tipo di costante sconosciuto: {kind}")
    proto.children = [read_function(reader) for _ in range(reader.integer())]
    reader.take(4 * reader.integer())  # istruzioni
    return proto


def load(data):
    if not data.startswith(HEADER):
        raise ValueError("intestazione non supportata")
    reader = Reader(data)
    reader.take(len(HEADER) + 4)  # intestazione e numero di prova
    proto = read_function(reader)
    if reader.position != len(data):
        raise ValueError("byte residui dopo il chunk")
    return proto
