#!/usr/bin/env python3
"""Attende che il banner dei compagni (menu 0x002f8c68, conteggio a +0x64) si attivi e cattura una sequenza di fotogrammi.
Uso: py -3.11 tools/watch_companions.py [secondi_massimi]  (dalla cartella tools; prima si preme a mano/da script ciò che avvia la battaglia)"""
import sys
import time

import pcsx2_play as play
from pcsx2_watch_gold import DebugServer

COUNT = 0x2F8C68 + 0x64


def main():
    limit = float(sys.argv[1]) if len(sys.argv) > 1 else 90
    server = DebugServer()
    end = time.time() + limit
    while time.time() < end:
        if server.word(COUNT):
            print("banner attivo, compagni:", server.word(COUNT))
            for index in range(4):
                server.call("pause")
                play.dump(server, f"cmp{index}")
                play.screenshot(f"cmp{index}")
                server.call("resume")
                time.sleep(1.2)
            return
        time.sleep(0.03)
    print("nessun banner")


if __name__ == "__main__":
    main()
