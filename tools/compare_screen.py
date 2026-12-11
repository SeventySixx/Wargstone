#!/usr/bin/env python3
"""Affianca la ricostruzione di una schermata alla cattura del gioco nello stesso istante.

Uso: py -3.11 tools/compare_screen.py NOME [--battle]
     prima: py -3.11 tools/pcsx2_play.py ... shot:NOME ram:NOME
Disegna analysis/ui/ram/NOME.bin con menu_screen.py (con --battle: battle_screen.py), la fotografa con Edge senza
finestra e scrive analysis/ui/compare/NOME.png: a sinistra il gioco, a destra la ricostruzione. Il confronto è a occhio;
nella cattura può restare uno scarto di un paio di pixel in verticale, uguale per tutta l'immagine.
"""
import subprocess
import sys
from pathlib import Path

from PIL import Image

import battle_screen
import menu_screen

EDGE = "C:/Program Files (x86)/Microsoft/Edge/Application/msedge.exe"


def main():
    name, battle = sys.argv[1], "--battle" in sys.argv
    ram = f"analysis/ui/ram/{name}.bin"
    if battle:
        battle_screen.DebugServer = lambda: menu_screen.Ram(ram)  # legge dalla copia invece che dall'emulatore
        sys.argv = sys.argv[:1]
        battle_screen.main()
        page = Path("analysis/ui/battle.html")
    else:
        subprocess.run([sys.executable, "tools/menu_screen.py", "--ram", ram], check=True)
        page = Path(f"analysis/ui/{name}.html")
    out = Path(f"analysis/ui/compare/{name}.png")
    out.parent.mkdir(parents=True, exist_ok=True)
    subprocess.run([EDGE, "--headless", "--enable-unsafe-swiftshader", "--use-angle=swiftshader",
                    "--allow-file-access-from-files", "--window-size=1040,800", "--virtual-time-budget=3000",
                    f"--screenshot={out.resolve()}", page.resolve().as_uri()], capture_output=True, check=True)
    real = Image.open(f"analysis/ui/shots/{name}.png").convert("RGB")
    mine = Image.open(out).convert("RGB").crop((0, 0, 1024, 768)).resize(real.size, Image.LANCZOS)
    width, height = real.size
    both = Image.new("RGB", (2 * width + 12, height), (255, 0, 0))
    both.paste(real, (0, 0))
    both.paste(mine, (width + 12, 0))
    both.save(out)
    print(out.resolve())


if __name__ == "__main__":
    main()
