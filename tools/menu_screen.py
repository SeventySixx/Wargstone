#!/usr/bin/env python3
"""Ridisegna in HTML i menu aperti, leggendo dal gioco in esecuzione su PCSX2 l'albero delle finestre.

Uso: py -3.11 tools/menu_screen.py            (scrive analysis/ui/menu.html)

[Letto] La finestra comune sta in *0x002f7264; i figli si disegnano da +0x1c seguendo il fratello +0x10. Finestra:
+0 visibile (byte), +6 stato (16 bit), +8..+0xe x, y, larghezza, altezza (x e y relative al genitore +0x20,
0x00234d08 e 0x00234cc0), +0x24 testo, +0x28 nome, +0x60 vtable. Le grafiche e i caratteri hanno il proprio nome a
+0, lo stesso di `Assets.xml`. I disegni per classe sono la voce 31 delle vtable (nomi originali dall'RTTI).
Delle grafiche disegnate dal programma (`UserGraphic`) sono ricostruiti solo il fondo in dissolvenza e la nebbia;
le altre sono elencate a schermo (quelle della battaglia le disegna battle_screen.py).
"""
import functools
import re
import struct
import sys
from pathlib import Path

import battle_screen as battle
from pcsx2_watch_gold import DebugServer
from xml_binary import load, to_text

ROOT_WINDOW = 0x2F7264
STATIC_ICON, STATIC_STRING, GAMEPAD_BUTTON = 0x2CC6D0, 0x2CC808, 0x2CB638
BUTTON, TEXT_BUTTON = 0x2CB8C0, 0x2CCA80


@functools.cache
def assets():
    """Da Assets/ps2/Assets.xml: file delle bitmap, ritagli, animazioni e grafiche del programma."""
    source = to_text(load("analysis/pak/Assets/ps2/Assets.xml")[0])
    bitmaps = dict(re.findall(r'<Bitmap tag="([^"]+)"[^>]*>([^<]+)</Bitmap>', source))
    images = {a["tag"]: a for a in (dict(re.findall(r'(\w+)="([^"]*)"', line))
                                    for line in re.findall(r"<BitmapImage [^>]*>", source))}
    animations = {tag: re.findall(r'<Frame image="([^"]+)"', body) for tag, body in
                  re.findall(r'<Animation tag="([^"]+)"[^>]*>(.*?)</Animation>', source, re.S)}
    user = set(re.findall(r'<UserGraphic tag="([^"]+)"', source))
    return bitmaps, images, animations, user


def picture_file(bitmap):
    """Il PNG estratto di una bitmap (la versione ps2, se c'è) con le sue misure."""
    path = assets()[0][bitmap].replace(chr(92), "/").replace("English/", "Italian/")
    folder, _, name = path.rpartition("/")
    for candidate in (f"{folder}/ps2/{name}", path):
        file = Path(f"analysis/png/{candidate}.png")
        if file.exists():
            return (f"../png/{candidate}.png", *battle.png_size(file))
    raise FileNotFoundError(path)


@functools.cache
def picture(bitmap):
    """Il PNG di una bitmap e le sue misure logiche (alcune sono salvate a metà risoluzione)."""
    images = assets()[1]
    url, width, height = picture_file(bitmap)
    uses = [i for i in images.values() if i["bitmap"] == bitmap]
    wide = max((int(i["x"]) + int(i["width"]) for i in uses), default=width)
    tall = max((int(i["y"]) + int(i["height"]) for i in uses), default=height)
    scale = 2 if wide > width or tall > height else 1
    return url, width * scale, height * scale


def stretched(html, url, source, total, x, y, width, height, opacity=1.0):
    """Il ritaglio `source` (x, y, larghezza, altezza) di un'immagine di misura `total`, steso su (x, y, width, height)."""
    sx, sy, sw, sh = source
    fx, fy = width / sw, height / sh
    html.append(f"<div style='position:absolute;left:{x}px;top:{y}px;width:{width}px;height:{height}px;"
                f"opacity:{opacity:.3f};"
                f"background:url(\"{url}\") -{sx * fx}px -{sy * fy}px/{total[0] * fx}px {total[1] * fy}px'></div>")


def backdrop_fading(server, html, x, y, width, height):
    """[Letto] 0x00157ef8: `bmp_skin_backdrop` a tutto schermo, con opacità che sale da 0 a 255 fra gli istanti
    gp-0x7a24 e gp-0x7a20 (poi resta piena). Le fasce laterali (fuori dallo schermo 4:3) non sono disegnate."""
    start, end = server.word(battle.GP - 0x7A28), server.word(battle.GP - 0x7A24)
    done = server.read(battle.GP - 0x7A20, 1)[0]
    now = server.word(0x318E48)
    opacity = 1.0 if done or now >= end or end == start else max(now - start, 0) / (end - start)
    url, total_w, total_h = picture("bmp_skin_backdrop")
    stretched(html, url, (0, 0, 1024, 768), (total_w, total_h), x, y, width, height, opacity)


def mist(server, html, x, y, width, height):
    """[Letto] 0x001317b8: due strati di quattro riquadri 1566x968 di `Mist.png` (ritaglio 1, 1, 254, 254), attorno ai
    punti in movimento 0x002f55b8/bc e 0x002f55c0/c4; opacità da 0x002f55a8 a 0x002f55ac fra gli istanti
    0x002f55b0 e 0x002f55b4 (orologio 0x002f7dbc)."""
    low, high, start, end, ax, ay, bx, by = struct.unpack("<8i", server.read(0x2F55A8, 32))
    now = server.word(0x2F7DBC)
    alpha = low + (now - start) * (high - low) // (end - start) if start and now < end else 255
    if not end or not alpha:
        return
    url, total_w, total_h = picture_file("bmp_mist")
    for cx, cy in ((ax, ay), (bx, by)):
        for left in (cx - 1566, cx):
            for top in (cy - 968, cy):
                stretched(html, url, (1, 1, 254, 254), (total_w, total_h), x + left, y + top, 1566, 968, alpha / 255)


USER_GRAPHICS = {"img_backdrop_fading": backdrop_fading, "img_mist": mist}


def graphic(server, html, missing, address, x, y, width, height):
    """Disegna la grafica all'indirizzo dato, stesa sulle misure del widget ([Letto] 0x00233590): immagine, primo
    fotogramma di un'animazione, grafica del programma o segnaposto."""
    if not address:
        return
    tag = battle.wide_string(server, server.word(address))
    bitmaps, images, animations, user = assets()
    if tag in USER_GRAPHICS:
        USER_GRAPHICS[tag](server, html, x, y, width, height)
        return
    if tag in animations:
        tag = animations[tag][0]
    if tag not in images:
        if tag != "img_blank":
            missing.append(f"{tag} a ({x}, {y})")
        return
    entry = images[tag]
    url, total_w, total_h = picture(entry["bitmap"])
    source = tuple(int(entry[k]) for k in ("x", "y", "width", "height"))
    stretched(html, url, source, (total_w, total_h), x, y, width, height)


def wrap(value, font, width):
    """Le righe di un testo in una casella: va a capo sugli spazi quando la riga supera la larghezza."""
    table_, _ = battle.glyphs(battle.fonts()[font]["file"].split(chr(92))[-1])
    measure = lambda t: sum(table_.get(ord(c), table_[ord("?")])["trailing"] for c in t)
    lines = []
    for paragraph in value.replace("\\n", "\n").split("\n"):
        words, line = paragraph.split(" "), ""
        for word in words:
            longer = f"{line} {word}" if line else word
            if line and measure(longer) > width:
                lines.append(line)
                longer = word
            line = longer
        lines.append(line)
    return lines, max(g["height"] for g in table_.values())


def label(server, html, font_address, value, x, y, width, flags):
    """[Ipotesi] allineamento: nei flag il valore 4 è centrato (visto su `str_turn`), 2 a destra, altrimenti a
    sinistra; il testo parte dall'alto della casella e va a capo se non ci sta."""
    if not font_address or not value:
        return
    font = battle.wide_string(server, server.word(font_address))
    if font not in battle.fonts():
        return
    align = "center" if flags & 4 else "right" if flags & 2 else "left"
    anchor = x + {"left": 0, "center": width // 2, "right": width}[align]
    lines, height = wrap(value, font, width)
    for i, line in enumerate(lines):
        if line:
            battle.text(html, line, anchor, y + i * height, align, font)


def window(server, html, missing, address, ox, oy, names):
    raw = server.read(address, 0x90)
    if not raw[0]:
        return
    state, x, y, width, height = struct.unpack_from("<5h", raw, 6)
    x, y = ox + x, oy + y
    word = lambda offset: struct.unpack_from("<I", raw, offset)[0]
    half = lambda offset: struct.unpack_from("<h", raw, offset)[0]
    value = battle.wide_string(server, word(0x24)) if word(0x24) else ""
    kind = word(0x60)
    if word(0x28):
        names.append((battle.wide_string(server, word(0x28)), x, y, width, height, value))
    if kind == STATIC_ICON:
        graphic(server, html, missing, word(0x64), x, y, width, height)
    elif kind == STATIC_STRING:
        label(server, html, word(0x64), value, x, y, width, word(0x68))
    elif kind in (BUTTON, TEXT_BUTTON):
        if 0 <= state <= 3:
            graphic(server, html, missing, word(0x6C + 4 * state), x, y, width, height)
        if kind == TEXT_BUTTON:
            label(server, html, word(0x84), value, x, y + half(0x8C) + 1 + (state == 2), width, word(0x88))
    elif kind == GAMEPAD_BUTTON and state == 0:
        graphic(server, html, missing, word(0x68), x, y, half(0x7C), height)
        label(server, html, word(0x74), value, x + half(0x80), y + half(0x7E), width - half(0x80), word(0x78))
    child = word(0x1C)
    while child:
        window(server, html, missing, child, x, y, names)
        child = server.word(child + 0x10)


def main():
    server = DebugServer()
    html = ["<!DOCTYPE html><meta charset='utf-8'><title>Menu</title>",
            "<body style='margin:0;background:#000'><div style='position:relative;width:1024px;height:768px;"
            "overflow:hidden'>", battle.colour_filters()]
    missing, names = [], []
    window(server, html, missing, server.word(ROOT_WINDOW), 0, 0, names)
    out = Path("analysis/ui/menu.html")
    out.parent.mkdir(parents=True, exist_ok=True)
    out.write_text("\n".join(html) + "</div>", encoding="utf-8")
    if "--list" in sys.argv:
        for entry in names:
            print(ascii(entry))
    print("non disegnate:", ", ".join(missing) or "nessuna")
    print("scritto", out.resolve())


if __name__ == "__main__":
    main()
