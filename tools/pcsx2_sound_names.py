#!/usr/bin/env python3
"""Lists the named resources (sounds, animations...) from the game's manager: object address -> name.

Usage: py -3.11 tools/pcsx2_sound_names.py [--out FILE] [--translate LOG]
The manager is `*(gp-0x6424)` with gp=0x2fd2f0; ordered tree with name at +0x10 (16-bit text) and object at +0x14 of the
nodes, children at +8 and +0xC (read from 0x00211d50). With --translate it replaces the `a0=0x...` addresses of a
`pcsx2_trace_play.py` log with the names. [Verified] 2026-12-16: 642 entries, 0x0070a410 = snd_buttdown.
"""
import argparse
import re
import sys
from pathlib import Path

sys.path.insert(0, str(Path(__file__).parent))
from pcsx2_watch_gold import DebugServer  # noqa: E402

GP = 0x2FD2F0


def name_at(server, pointer):
    raw = server.read(pointer, 64)
    if raw[1:2] == b"\0":
        return raw.decode("utf-16-le", "replace").split("\0")[0]
    return raw.split(b"\0")[0].decode("latin-1")


def resources(server):
    manager = server.word(GP - 0x6424)
    header = server.word(manager + 4)
    stack, seen, names = [server.word(header + 4)], set(), {}
    while stack:
        node = stack.pop()
        if node in seen or node in (0, header):
            continue
        seen.add(node)
        names[server.word(node + 0x14)] = name_at(server, server.word(node + 0x10))
        stack += [server.word(node + 8), server.word(node + 0xC)]
    return names


def main():
    parser = argparse.ArgumentParser(description=__doc__)
    parser.add_argument("--out")
    parser.add_argument("--translate")
    args = parser.parse_args()
    names = resources(DebugServer())
    if args.out:
        Path(args.out).write_text("".join(f"0x{a:08x}\t{n}\n" for a, n in sorted(names.items())), encoding="utf-8")
    if args.translate:
        for line in Path(args.translate).read_text().splitlines():
            match = re.search(r"a0=0x([0-9a-f]+)", line)
            label = names.get(int(match.group(1), 16), "?") if match else ""
            print(f"{line[:9]}{label:<22}{line[9:].split(' a0=')[0].strip()}")
    print(len(names), "entries", file=sys.stderr)


if __name__ == "__main__":
    main()
