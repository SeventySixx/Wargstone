#!/usr/bin/env python3
"""Salva la RAM dell'EE (0x00100000-0x02000000) in un file, per le scansioni differenziali (es. cursore).
Uso: pcsx2_ram_snapshot.py FILE   (richiede PCSX2 con DebugServer, docs/TOOLS.md)"""
import sys

from pcsx2_watch_gold import DebugServer

START, END, CHUNK = 0x00100000, 0x02000000, 0x10000


def main():
    server = DebugServer()
    with open(sys.argv[1], "wb") as out:
        for base in range(START, END, CHUNK):
            out.write(server.read(base, CHUNK))


if __name__ == "__main__":
    main()
