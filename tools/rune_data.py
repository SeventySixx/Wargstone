"""Reads Assets/Runes/Runes.xml (the game's binary XML, UTF-16LE strings) and prints the tables.

Usage: py -3.11 tools/rune_data.py FILE_Runes.xml [FILE_RunesText.xml]
[Verified] After the 8-byte header (u32 bytes of the nodes, u32 bytes of the strings) the string block starts at 8 +
first u32 and is a sequence of zero-terminated strings: every element is its name followed by name/value pairs of its
attributes (empty value = null string). [Hypothesis] The node structure is not decoded: the records are rebuilt from the
order of the strings.
"""
import struct
import sys

ELEMENTS = {"Base", "Power", "Modifier", "BaseModifier"}


def strings(data):
    start = 8 + struct.unpack_from("<I", data, 0)[0]
    text = data[start:].decode("utf-16le", errors="replace")
    return text.split("\0")


def records(data):
    tokens = strings(data)
    out, i = [], 0
    while i < len(tokens):
        if tokens[i] in ELEMENTS and i + 1 < len(tokens) and tokens[i + 1] in ("id", "base"):
            kind, fields = tokens[i], []
            i += 1
            while i + 1 < len(tokens) and tokens[i] not in ELEMENTS and tokens[i] != "":
                fields.append((tokens[i], tokens[i + 1]))
                i += 2
            out.append((kind, fields))
        else:
            i += 1
    return out


def main():
    data = open(sys.argv[1], "rb").read()
    for kind, fields in records(data):
        print(kind, " ".join(f"{k}={v}" for k, v in fields))


if __name__ == "__main__":
    main()
