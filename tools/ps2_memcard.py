#!/usr/bin/env python3
"""Elenca ed estrae i file di una memory card PS2 (immagine .ps2 di PCSX2), in sola lettura.

Uso: py -3.11 tools/ps2_memcard.py CARD [--only NOME] [--extract CARTELLA]
Con --only si considerano solo i file della cartella NOME (per Puzzle Quest PAL: BESLES-54995): una card contiene
anche i salvataggi di altri giochi, che non vanno copiati.
Formato: superblocco "Sony PS2 Memory Card Format", pagine da 512 byte (più 16 di controllo nell'immagine),
FAT a due livelli, voci di cartella da 512 byte. [Verificato] sulle card di PCSX2 del progetto.
"""
import argparse
import struct
from pathlib import Path

MAGIC = b"Sony PS2 Memory Card Format "
END = 0x7FFFFFFF


class Card:
    def __init__(self, path):
        self.raw = Path(path).read_bytes()
        if not self.raw.startswith(MAGIC):
            raise ValueError("non è una memory card PS2 formattata")
        self.page, self.pages_per_cluster = struct.unpack_from("<2H", self.raw, 0x28)
        clusters, self.first_data, _, self.root = struct.unpack_from("<4I", self.raw, 0x30)
        self.ifc = struct.unpack_from("<32I", self.raw, 0x50)
        pages = clusters * self.pages_per_cluster
        self.stride = len(self.raw) // pages  # 528 con i byte di controllo, 512 senza

    def cluster(self, number):
        first = number * self.pages_per_cluster
        return b"".join(self.raw[p * self.stride: p * self.stride + self.page]
                        for p in range(first, first + self.pages_per_cluster))

    def words(self, number):
        data = self.cluster(number)
        return struct.unpack(f"<{len(data) // 4}I", data)

    def next(self, number):
        per = self.page * self.pages_per_cluster // 4
        index = number // per
        value = self.words(self.words(self.ifc[index // per])[index % per])[number % per]
        return value & END

    def chain(self, start, length):
        data, number = bytearray(), start
        while len(data) < length and number != END:
            data += self.cluster(self.first_data + number)
            number = self.next(number)
        return bytes(data[:length])

    def directory(self, start, count):
        data = self.chain(start, count * 512)
        for at in range(0, len(data), 512):
            mode, length, first = struct.unpack_from("<H2xI8xI", data, at)
            name = data[at + 0x40: at + 0x60].split(b"\0")[0].decode("latin-1")
            if mode & 0x8000 and name not in (".", ".."):
                yield name, bool(mode & 0x20), length, first

    def walk(self, start=None, count=None, prefix=""):
        if start is None:
            start = self.root
            count = struct.unpack_from("<I", self.cluster(self.first_data + start), 4)[0]
        for name, is_directory, length, first in self.directory(start, count):
            if is_directory:
                yield from self.walk(first, length, f"{prefix}{name}/")
            else:
                yield prefix + name, self.chain(first, length)


def main():
    parser = argparse.ArgumentParser(description=__doc__)
    parser.add_argument("card")
    parser.add_argument("--only", metavar="NOME")
    parser.add_argument("--extract", metavar="CARTELLA")
    args = parser.parse_args()
    for name, data in Card(args.card).walk():
        if args.only and not name.startswith(args.only + "/"):
            continue
        print(f"{len(data):8d}  {name}")
        if args.extract:
            target = Path(args.extract) / name
            if ".." in target.parts:
                raise ValueError(f"nome non valido: {name}")
            target.parent.mkdir(parents=True, exist_ok=True)
            target.write_bytes(data)


if __name__ == "__main__":
    main()
