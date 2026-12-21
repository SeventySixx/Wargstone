#!/usr/bin/env python3
"""Shows the board cursor and the gem under it; with --set changes that gem.

Cursor (verified on 4 positions): 0-based column at 0x002f919c, 1-based row at 0x002f91a0 (same convention as the cells:
cell (x, y) at grid + x*0x48 + y*8, grid = *0x002f60b8). Valid with the board still on the player's turn.
--cell COLUMN ROW uses that cell instead of the cursor. --set accepts a name (terra, fuoco, aria, acqua, teschio,
stella, oro, rosso) or a number. The gem is written into the cell table: the picture on screen may update only at the
next move. Requires PCSX2 with DebugServer (docs/public/TECHNICAL_NOTES.md). SLES-54995 only.
"""
import argparse
import struct

from pcsx2_watch_gold import DebugServer

CURSOR_X, CURSOR_Y, GRID = 0x002F919C, 0x002F91A0, 0x002F60B8
NAMES = {1: "earth", 2: "fire", 3: "air", 4: "water", 5: "skull", 6: "star", 7: "gold", 15: "red"}


def main():
    parser = argparse.ArgumentParser(description=__doc__)
    parser.add_argument("--cell", nargs=2, type=int, metavar=("COLUMN", "ROW"),
                        help="the given cell instead of the cursor (column and row from 1 to 8)")
    parser.add_argument("--set", dest="gem", help="name or number of the gem to write under the cursor")
    args = parser.parse_args()
    server = DebugServer()
    if args.cell:
        x, y = args.cell[0] - 1, args.cell[1]
    else:
        x, y = struct.unpack("<ii", server.read(CURSOR_X, 4) + server.read(CURSOR_Y, 4))
    grid = server.word(GRID)
    address = grid + x * 0x48 + y * 8
    old = struct.unpack("<i", server.read(address, 4))[0]
    print(f"{'cell' if args.cell else 'cursor'}: column {x + 1}, row {y}; gem {NAMES.get(old, old)} ({old}) at {address:#x}")
    if args.gem:
        by_name = {name: number for number, name in NAMES.items()}
        value = by_name[args.gem] if args.gem in by_name else int(args.gem)
        server.call("write_memory", address=address, data=struct.pack("<i", value).hex())
        print(f"written {NAMES.get(value, value)} ({value})")


if __name__ == "__main__":
    main()
