#!/usr/bin/env python3
"""Saves the EE RAM (0x00100000-0x02000000) into a file, for differential scans (e.g. cursor). Usage:
pcsx2_ram_snapshot.py FILE   (requires PCSX2 with DebugServer, docs/public/TECHNICAL_NOTES.md)"""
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
