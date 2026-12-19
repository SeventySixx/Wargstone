"""Compares the text dictionary in memory (object of 0x0021b470) with the .xml files read by xml_binary.py.

Usage: py -3.11 tools/pcsx2_check_texts.py [Language]   (PCSX2 with the game started; read only)
"""
import struct
import sys
from pathlib import Path

import xml_binary
from pcsx2_watch_gold import DebugServer

TEXTS = 0x002F6F98  # pointer to the object: +4 head of the std::map, +8 number of entries


class CachedMemory:
    """Reads in blocks of 64 KB: the dictionary has thousands of small nodes."""

    BLOCK = 0x10000

    def __init__(self, server):
        self.server, self.blocks = server, {}

    def read(self, address, length):
        out = b""
        while length > 0:
            base = address & ~(self.BLOCK - 1)
            if base not in self.blocks:
                self.blocks[base] = self.server.read(base, self.BLOCK)
            part = self.blocks[base][address - base:address - base + length]
            out += part
            address, length = address + len(part), length - len(part)
        return out

    def word(self, address):
        return struct.unpack("<I", self.read(address, 4))[0]


def wide(server, pointer):
    """Game string: UTF-16 characters at `pointer`, length in the two preceding bytes."""
    if not pointer:
        return ""
    length = struct.unpack("<H", server.read(pointer - 2, 2))[0]
    return server.read(pointer, 2 * length).decode("utf-16-le") if length else ""


def memory_texts(server):
    manager = server.word(TEXTS)
    header, count = server.word(manager + 4), server.word(manager + 8)
    entries, stack = {}, [server.word(header + 4)]
    while stack:
        node = stack.pop()
        if not node:
            continue
        _, _, left, right, key, value = struct.unpack("<6I", server.read(node, 24))
        entries[wide(server, key)] = wide(server, value)
        stack += [left, right]
    return entries, count


def file_texts(language):
    files = {}
    for path in sorted(Path("analysis/pak", language).rglob("*.xml")):
        result = xml_binary.load(path)
        if not result:
            continue
        for root in result[0]["children"]:
            if root["name"] != "TextLibrary":
                continue
            entries = {}
            for item in root["children"]:
                tag = dict(item["attributes"]).get("tag", "")
                if item["name"] == "Text" and tag:
                    entries.setdefault(tag, "".join(c for c in item["children"] if isinstance(c, str)))
            files[path] = entries
    return files


def main():
    language = sys.argv[1] if len(sys.argv) > 1 else "Italian"
    memory, count = memory_texts(CachedMemory(DebugServer()))
    files = file_texts(language)
    # The loaded files are those whose keys are all in the dictionary.
    loaded = {path: entries for path, entries in files.items() if entries and entries.keys() <= memory.keys()}
    union = {}
    for entries in loaded.values():
        union.update(entries)
    different = [key for key, value in union.items() if memory[key] != value]
    missing = memory.keys() - union.keys()
    print(f"entries in memory {len(memory)} (counter {count}); files loaded {len(loaded)}: "
          f"{', '.join(sorted(path.name for path in loaded))}")
    print(f"entries compared {len(union)}, different values {len(different)}, entries without file {len(missing)}")
    for key in different[:5]:
        print("different:", key, repr(memory[key][:60]), repr(union[key][:60]))


if __name__ == "__main__":
    sys.stdout.reconfigure(encoding="utf-8")
    main()
