"""Compares a menu read by `decomp/cMenu` (build/list_menu) with the windows of the game running on PCSX2.

Usage: py -3.11 tools/check_menu.py MenuName [MenuName...]     e.g. SinglePlayerMenu
The menu must be open. For every widget of the file it looks for a window with the same name and rectangle and, for
texts and buttons, compares the text options.
"""
import struct
import subprocess
import sys
from pathlib import Path

import battle_screen as battle
from pcsx2_watch_gold import DebugServer

FLAGS_AT = {0x2CC808: 0x68, 0x2CCA80: 0x88, 0x2CB638: 0x78, 0x2CBA00: 0x88}  # class -> offset of the options


def live(server):
    found = []

    def walk(address, ox, oy):
        raw = server.read(address, 0xC0)
        word = lambda offset: struct.unpack_from("<I", raw, offset)[0]
        x, y, width, height = struct.unpack_from("<4h", raw, 8)
        x, y = x + ox, y + oy
        kind = word(0x60)
        name = battle.wide_string(server, word(0x28)) if word(0x28) else ""
        if name:
            found.append((name, x, y, width, height, word(FLAGS_AT[kind]) if kind in FLAGS_AT else None, kind))
        child = word(0x1C)
        while child:
            walk(child, x, y)
            child = server.word(child + 0x10)

    walk(server.word(0x2F7264), 0, 0)
    return found


def main():
    windows = live(DebugServer())
    for menu in sys.argv[1:]:
        path = Path(f"analysis/pak/Assets/Screens/ps2/{menu}.xml")
        listed = subprocess.run([str(Path("build/list_menu.exe").resolve()), str(path)], capture_output=True, text=True, check=True).stdout
        remaining = list(windows)
        missing, moved, flags, matched = [], [], [], 0
        for line in listed.splitlines():
            _, name, *numbers = line.split()
            x, y, width, height, option = map(int, numbers)
            same = [w for w in remaining if w[0] == name]
            exact = [w for w in same if w[1:5] == (x, y, width, height)]
            if not same:
                missing.append(name)
                continue
            if not exact:
                moved.append((name, (x, y, width, height), same[0][1:5]))
                continue
            remaining.remove(exact[0])
            matched += 1
            if exact[0][5] is not None and exact[0][5] != option:
                flags.append((name, hex(option), hex(exact[0][5])))
        print(f"{menu}: {matched} uguali, {len(moved)} spostati, {len(missing)} assenti, {len(flags)} opzioni diverse")
        for label, items in (("spostati", moved), ("assenti", missing[:10]), ("opzioni (file, gioco)", flags)):
            if items:
                print("  ", label, items[:12])


if __name__ == "__main__":
    main()
