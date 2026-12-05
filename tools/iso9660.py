"""Lettore ISO 9660 minimale: elenco ed estrazione di file da un'immagine a 2048 byte/settore."""
import argparse
import struct
from dataclasses import dataclass
from pathlib import Path

SECTOR = 2048


@dataclass
class Entry:
    path: str
    lba: int
    size: int
    is_dir: bool


def parse_records(data):
    """Restituisce (nome, lba, dimensione, is_dir) per ogni record di una directory."""
    offset = 0
    while offset < len(data):
        length = data[offset]
        if length == 0:
            # I record non attraversano il confine di settore: si salta al successivo.
            offset = (offset // SECTOR + 1) * SECTOR
            continue
        record = data[offset:offset + length]
        name = record[33:33 + record[32]]
        if name not in (b"\x00", b"\x01"):
            lba = struct.unpack_from("<I", record, 2)[0]
            size = struct.unpack_from("<I", record, 10)[0]
            yield name.decode("ascii").split(";")[0], lba, size, bool(record[25] & 2)
        offset += length


def read_extent(stream, lba, size):
    stream.seek(lba * SECTOR)
    data = stream.read(size)
    if len(data) != size:
        raise ValueError(f"immagine troncata a LBA {lba}")
    return data


def walk(stream):
    descriptor = read_extent(stream, 16, SECTOR)
    if descriptor[:6] != b"\x01CD001":
        raise ValueError("Primary Volume Descriptor non trovato")
    root_lba = struct.unpack_from("<I", descriptor, 158)[0]
    root_size = struct.unpack_from("<I", descriptor, 166)[0]
    pending = [("", root_lba, root_size)]
    while pending:
        prefix, lba, size = pending.pop()
        for name, child_lba, child_size, is_dir in parse_records(read_extent(stream, lba, size)):
            path = f"{prefix}{name}"
            yield Entry(path, child_lba, child_size, is_dir)
            if is_dir:
                pending.append((f"{path}/", child_lba, child_size))


def main():
    parser = argparse.ArgumentParser(description=__doc__)
    parser.add_argument("image")
    parser.add_argument("--extract", nargs="+", default=[], help="percorsi interni da estrarre")
    parser.add_argument("--out", default="analysis/disc")
    args = parser.parse_args()
    with open(args.image, "rb") as stream:
        entries = sorted(walk(stream), key=lambda e: e.lba)
        if not args.extract:
            for entry in entries:
                kind = "D" if entry.is_dir else "F"
                print(f"{kind} {entry.lba:>7} {entry.size:>11} {entry.path}")
            return
        by_path = {e.path: e for e in entries if not e.is_dir}
        for path in args.extract:
            entry = by_path[path]
            target = Path(args.out, path)
            target.parent.mkdir(parents=True, exist_ok=True)
            # "xb": non sovrascrive file già estratti.
            with open(target, "xb") as output:
                output.write(read_extent(stream, entry.lba, entry.size))
            print(f"{path} -> {target} (LBA {entry.lba}, {entry.size} byte)")


if __name__ == "__main__":
    main()
