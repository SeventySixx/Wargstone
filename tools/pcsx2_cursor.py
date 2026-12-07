#!/usr/bin/env python3
"""Mostra il cursore del tabellone e la gemma sotto di esso; con --set cambia quella gemma.

Cursore (verificato su 4 posizioni): colonna con base 0 a 0x002f919c, riga con base 1 a 0x002f91a0 (stessa convenzione
delle celle: cella (x, y) a grid + x*0x48 + y*8, grid = *0x002f60b8). Valido a tabellone fermo sul turno del giocatore.
--cell COLONNA RIGA usa quella cella al posto del cursore. --set accetta un nome (terra, fuoco, aria, acqua, teschio, stella, oro, rosso) o un numero. La gemma è scritta nella
tabella delle celle: l'immagine sullo schermo può aggiornarsi solo alla mossa successiva.
Richiede PCSX2 con DebugServer (docs/TOOLS.md). Solo SLES-54995.
"""
import argparse
import struct

from pcsx2_watch_gold import DebugServer

CURSOR_X, CURSOR_Y, GRID = 0x002F919C, 0x002F91A0, 0x002F60B8
NAMES = {1: "terra", 2: "fuoco", 3: "aria", 4: "acqua", 5: "teschio", 6: "stella", 7: "oro", 15: "rosso"}


def main():
    parser = argparse.ArgumentParser(description=__doc__)
    parser.add_argument("--cell", nargs=2, type=int, metavar=("COLONNA", "RIGA"),
                        help="invece del cursore, la cella indicata (colonna e riga da 1 a 8)")
    parser.add_argument("--set", dest="gem", help="nome o numero della gemma da scrivere sotto il cursore")
    args = parser.parse_args()
    server = DebugServer()
    if args.cell:
        x, y = args.cell[0] - 1, args.cell[1]
    else:
        x, y = struct.unpack("<ii", server.read(CURSOR_X, 4) + server.read(CURSOR_Y, 4))
    grid = server.word(GRID)
    address = grid + x * 0x48 + y * 8
    old = struct.unpack("<i", server.read(address, 4))[0]
    print(f"{'cella' if args.cell else 'cursore'}: colonna {x + 1}, riga {y}; gemma {NAMES.get(old, old)} ({old}) a {address:#x}")
    if args.gem:
        by_name = {name: number for number, name in NAMES.items()}
        value = by_name[args.gem] if args.gem in by_name else int(args.gem)
        server.call("write_memory", address=address, data=struct.pack("<i", value).hex())
        print(f"scritto {NAMES.get(value, value)} ({value})")


if __name__ == "__main__":
    main()
