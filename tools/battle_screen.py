"""Compone la schermata di battaglia in analysis/ui/battle.html con il tabellone letto da PCSX2.

Serve a confrontare a occhio la ricostruzione con il gioco (docs/analysis/ui.md). Richiede le immagini convertite in
analysis/png (tools/ps2_texture.py) e una battaglia in corso nell'emulatore. Va eseguito dalla radice del progetto.
"""
from pathlib import Path

from pcsx2_watch_gold import DebugServer

GP = 0x2FD2F0
GRID_X, GRID_Y = 312, 196  # Screens/ps2/GameMenu.xml, icon_grid
CELL = 50                  # 0x001ad920


def grid_pointer(server):
    """Il singleton della griglia: il primo `lw rt, offset($gp)` di 0x001a87d0."""
    code = server.read(0x1A87D0, 0x20)
    for i in range(0, len(code), 4):
        word = int.from_bytes(code[i:i + 4], "little")
        if word >> 26 == 0x23 and (word >> 21) & 31 == 28:
            offset = word & 0xFFFF
            return server.word(GP + offset - (0x10000 if offset & 0x8000 else 0))
    raise RuntimeError("griglia non trovata")


def source_rect(gem):
    """[Letta] 0x001a8960..0x001a8aa8: ritaglio in Skin_Gems_Grid, lato disegnato e rientro."""
    if 1 <= gem <= 7:
        return (gem - 1) * 72, 0, 71, 48, 1
    if 8 <= gem <= 14:
        return (gem - 8) * 72, 72, 71, 48, 1
    if gem == 15:  # teschio rosso, primo fotogramma
        return 0, 288, 100, 68, -9
    if gem in (16, 17):
        return (gem - 16) * 72 + 72, 216, 71, 48, 1
    return None


def main():
    server = DebugServer()
    grid = grid_pointer(server)
    cells = server.read(grid, 8 * 9 * 8)  # 8 colonne di 9 righe da 8 byte; la riga 0 è fuori schermo
    html = ["<!DOCTYPE html><meta charset='utf-8'><title>Battaglia</title>",
            "<body style='margin:0;background:#000'><div style='position:relative;width:1024px;height:768px;"
            "overflow:hidden'>",
            "<img src='../png/Assets/Skin/ps2/Skin_Backdrop_Battle.png.png' style='position:absolute;width:1024px'>"]
    for row in range(1, 9):
        letters = []
        for column in range(8):
            gem = cells[column * 72 + row * 8]
            letters.append(str(gem))
            rect = source_rect(gem)
            if rect is None:
                continue
            x, y, size, drawn, inset = rect
            html.append(f"<div style='position:absolute;left:{GRID_X + column * CELL + inset}px;"
                        f"top:{GRID_Y + (row - 1) * CELL + inset}px;width:{size}px;height:{size}px;"
                        f"background:url(../png/Assets/Skin/Skin_Gems_Grid.png.png) -{x}px -{y}px;"
                        f"transform-origin:0 0;transform:scale({drawn / size})'></div>")
        print(" ".join(f"{g:>2}" for g in letters))
    out = Path("analysis/ui/battle.html")
    out.parent.mkdir(parents=True, exist_ok=True)
    out.write_text("\n".join(html) + "</div>", encoding="utf-8")
    print("scritto", out.resolve())


if __name__ == "__main__":
    main()
