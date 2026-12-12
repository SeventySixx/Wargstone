#!/usr/bin/env python3
"""Ridisegna un fotogramma dei titoli di coda (`CreditsMenu`, callback `img_credits`) a un dato scorrimento.

Uso: py -3.11 tools/credits.py SCORRIMENTO [--end]   (scrive analysis/ui/credits.html; senza gioco in esecuzione)

[Letto] (non verificato dal vivo: nessun menu del gioco apre i titoli di coda, `0x0010cd08` li apre con un parametro
che fissa +0x68, «dopo la fine»):
- `0x0010e7c8`: elenco di voci (testo, tipo) a +0x44; scorrimento (float) a +0x54, all'apertura 475 (`0x43ed8000`) e cala di
  40 pixel al secondo (`vf02` 0x0010e720); fonti: tipo 1 `font_button_yellow` (major_heading), tipo 2 `font_button`
  (minor_heading), tipo 3 `font_button` (text), tipo 4 `font_heading` («Fine», [THE_END], messa per prima solo se +0x68);
  tipo 0 (blank) lascia spazio. La riga y = scorrimento + somma delle altezze precedenti; visibile fra 0 e 0x203 (515); alpha =
  y·255/125 sotto 126, 255 − (y−0x186)·255/125 da 0x186, altrimenti 255. Testo centrato a metà del widget (512),
  a y = 117 + riga. L'altezza di un tipo è il campo +6 del carattere ([Ipotesi]: `lineheight` di Font.xml, 34).
- Layout: `Assets/Screens/ps2/CreditsMenu.xml` (fondo nero 0,117 1024×649, bordo superiore 0,0 1024×117, pannelli laterali).
- Testi: `Italian/ps2/Credits.xml` (righe con `type`).
"""
import re
import sys
from pathlib import Path

import battle_screen as battle
from xml_binary import load, to_text

KIND = {"major_heading": 1, "minor_heading": 2, "text": 3, "title": 4}
FONT = {1: "font_button_yellow", 2: "font_button", 3: "font_button", 4: "font_heading", 0: "font_button"}


def entries(ending=False):
    source = to_text(load("analysis/pak/Italian/ps2/Credits.xml")[0])
    lines = []
    if ending:
        lines.append(("Fine", 4))  # [Letto] testo di [THE_END] in italiano
    for kind, value in re.findall(r'<Line type="(\w+)"(?:/>|>([^<]*)</Line>)', source):
        lines.append((value, KIND.get(kind, 0)))
    return lines


def lines(html, scroll, ending=False):
    fonts = battle.fonts()
    height = {kind: int(fonts[name]["lineheight"]) or 34 for kind, name in FONT.items()}
    cumulative = 0
    for value, kind in entries(ending):
        line = int(scroll) + cumulative
        cumulative += height[kind]
        if line < 0 or kind == 0:
            continue
        if line > 0x203:
            break
        if line < 0x7E:
            alpha = line * 255 // 0x7D
        elif 0 <= line - 0x186 < 0x7E:
            alpha = 255 - (line - 0x186) * 255 // 0x7D
        else:
            alpha = 255
        battle.text(html, value, 512, 117 + line, "center", FONT[kind], alpha / 255)


def draw(server, html, *_):
    """Callback `img_credits` per `menu_screen`: scorrimento (float) a +0x54 e «dopo la fine» a +0x68 del menu 0x002F8FC0."""
    import struct
    scroll = struct.unpack("<f", server.read(0x2F8FC0 + 0x54, 4))[0]
    lines(html, scroll, bool(server.read(0x2F8FC0 + 0x68, 1)[0]))


def render(scroll, ending=False):
    html = ["<!DOCTYPE html><meta charset='utf-8'><title>Titoli di coda</title><body style='margin:0;background:#000'>",
            "<div style='position:relative;width:1024px;height:768px;overflow:hidden;background:#000'>",
            battle.colour_filters()]
    lines(html, scroll, ending)
    html.append("</div>")
    return html


def main():
    scroll = float(sys.argv[1]) if len(sys.argv) > 1 else 475
    out = Path("analysis/ui/credits.html")
    out.write_text("\n".join(render(scroll, "--end" in sys.argv)), encoding="utf-8")
    print("scritto", out.resolve())


if __name__ == "__main__":
    main()
