#!/usr/bin/env python3
"""Redraws a frame of the credits (`CreditsMenu`, callback `img_credits`) at a given scroll.

Usage: py -3.11 tools/credits.py SCROLL [--end]   (writes analysis/ui/credits.html; without the game running)

[Read] (not verified live: no menu of the game opens the credits, `0x0010cd08` opens them with a parameter that sets
+0x68, "after the end"):
- `0x0010e7c8`: list of entries (text, type) at +0x44; scroll (float) at +0x54, on opening 475 (`0x43ed8000`) and it
  drops by
  40 pixels per second (`vf02` 0x0010e720); fonts: type 1 `font_button_yellow` (major_heading), type 2 `font_button`
  (minor_heading), type 3 `font_button` (text), type 4 `font_heading` ("The End", [THE_END], put first only if +0x68);
  type 0 (blank) leaves space. Row y = scroll + sum of the previous heights; visible between 0 and 0x203 (515); alpha =
  y·255/125 below 126, 255 − (y−0x186)·255/125 from 0x186, otherwise 255. Text centred at the middle of the widget
  (512),
  at y = 117 + row. The height of a type is field +6 of the font ([Hypothesis]: `lineheight` of Font.xml, 34).
- Layout: `Assets/Screens/ps2/CreditsMenu.xml` (black background 0,117 1024×649, top border 0,0 1024×117, side panels).
- Texts: `Italian/ps2/Credits.xml` (rows with `type`).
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
        lines.append(("Fine", 4))  # [Read] text of [THE_END] in Italian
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
    """`img_credits` callback for `menu_screen`: scroll (float) at +0x54 and "after the end" at +0x68 of menu
0x002F8FC0."""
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
