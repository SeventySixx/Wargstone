"""Reads DATA.PAK (listing and extraction). Reconstructed format: see docs/public/TECHNICAL_NOTES.md.

The archive may be a file of its own or an interval of the disc image (--offset).
"""
import argparse
import struct
from dataclasses import dataclass
from pathlib import Path

SECTOR = 2048


@dataclass
class PakFile:
    path: str
    sector: int
    size: int


def safe_name(name):
    """The names come from the archive: they must not be able to leave the destination folder."""
    if name in ("", ".", "..") or any(c in '/\:*?"<>|' or ord(c) < 32 for c in name):
        raise ValueError(f"invalid name in the archive: {name!r}")
    return name


def parse_directory(stream, base=0):
    stream.seek(base)
    data_size, table_size, version, table_offset = struct.unpack("<4I", stream.read(16))
    if version != 1:
        raise ValueError(f"unknown version: {version}")
    stream.seek(base + table_offset)
    data = stream.read(data_size)
    words = struct.unpack(f"<{table_size // 4}I", data[:table_size])
    names = data[table_size:]

    def name_at(offset):
        return names[offset:names.index(b"\0", offset)].decode("latin-1")

    files, cursor = [], 5

    def walk(prefix, record):
        nonlocal cursor
        _, file_count, zero_a, dir_count, zero_b = record
        if zero_a or zero_b:
            raise ValueError("unexpected folder field")
        for _ in range(file_count):
            name, sector, size = words[cursor:cursor + 3]
            cursor += 3
            files.append(PakFile(prefix + safe_name(name_at(name)), sector, size))
        # The subfolder headers are contiguous; the contents follow depth first.
        children = [words[cursor + 5 * i:cursor + 5 * i + 5] for i in range(dir_count)]
        cursor += 5 * dir_count
        for child in children:
            walk(f"{prefix}{safe_name(name_at(child[0]))}/", child)

    walk("", words[:5])  # the root's name ("\") does not enter the paths
    if cursor != len(words):
        raise ValueError(f"table not fully consumed: {cursor} of {len(words)} words")
    return files


def extract(stream, base, entry, out):
    target = Path(out, entry.path)
    target.parent.mkdir(parents=True, exist_ok=True)
    stream.seek(base + entry.sector * SECTOR)
    data = stream.read(entry.size)
    if len(data) != entry.size:
        raise ValueError(f"truncated archive: {entry.path}")
    with open(target, "xb") as output:  # does not overwrite
        output.write(data)


def main():
    parser = argparse.ArgumentParser(description=__doc__)
    parser.add_argument("archive")
    parser.add_argument("--offset", type=int, default=0, help="start byte of the archive in the file")
    parser.add_argument("--extract", metavar="DIR", help="extracts into DIR")
    parser.add_argument("--suffix", action="append", help="limit to the given extensions, e.g. .lua")
    args = parser.parse_args()
    with open(args.archive, "rb") as stream:
        files = parse_directory(stream, args.offset)
        if args.suffix:
            files = [f for f in files if f.path.lower().endswith(tuple(s.lower() for s in args.suffix))]
        for entry in files:
            if args.extract:
                extract(stream, args.offset, entry, args.extract)
            else:
                print(f"{entry.sector:>7} {entry.size:>10} {entry.path}")
    if args.extract:
        print("extracted", len(files))


if __name__ == "__main__":
    main()
