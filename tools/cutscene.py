#!/usr/bin/env python3
"""Ridisegna un fotogramma di una scena animata (`Assets/CutScenes/*.xml` + testi `Italian/CutScenes/*.xml`).

Uso: py -3.11 tools/cutscene.py Chap1_Intro TEMPO_MS [--out FILE]   (scrive analysis/ui/cutscene.html)

[Letto] formato (dati, non codice): `SlideShow duration x y width height`; `Bitmap` (file); `Clear` (rettangolo nero);
`Image` (ritaglio di una bitmap); `Display image start duration [x y width height]` con `Key parameter value time` che
interpolano linearmente (`alpha`, `x`, `y`...). Il testo (`CutScene`) ha il carattere `font`, il centro del testo
(`textx`, `texty`) e righe `Text time`, che restano fino alla successiva. Le bitmap hanno 1024x1024 logici, il file estratto
è a metà ([Verificato] 512x512). Un `Display` senza x/y sta a (0, 0) dell'area; senza misure ha quelle dell'immagine ([Letto] 0x001e2ca8).
L'icona di fine scena (`Image 0`) non è ridisegnata. Le regole complete sono in `decomp/cCutScene`.
"""
import re
import sys
from pathlib import Path

import battle_screen as battle
from xml_binary import load, to_text


def parse(path):
    return battle.elements(load(str(path))[0], "SlideShow")


def render(name, time_ms):
    shows = load(f"analysis/pak/Assets/CutScenes/{name}.xml")
    text_tree = load(f"analysis/pak/Italian/CutScenes/{name}.xml")
    source = to_text(shows[0])
    scene = to_text(text_tree[0])
    area = [int(v) for v in re.search(r'<SlideShow duration="\d+" x="(-?\d+)" y="(-?\d+)" width="(\d+)" height="(\d+)"', source).groups()]
    html = ["<!DOCTYPE html><meta charset='utf-8'><title>Scena</title><body style='margin:0;background:#000'>",
            "<div style='position:relative;width:1024px;height:768px;overflow:hidden;background:#000'>"]
    bitmaps = dict(re.findall(r'<Bitmap id="(\d+)" file="([^"]+)"', source))
    images = {i: (b, int(x), int(y), int(w), int(h)) for i, b, x, y, w, h in re.findall(
        r'<Image id="(\d+)" bitmap="(\d+)" x="(-?\d+)" y="(-?\d+)" width="(\d+)" height="(\d+)"', source)}
    left, top, width, height = area
    html.append(battle.colour_filters())  # il colore del carattere (font_system = 220,200,180) è un filtro
    html.append(f"<div style='position:absolute;left:{left}px;top:{top}px;width:{width}px;height:{height}px;overflow:hidden'>")
    for block in re.finditer(r'<Display image="(\d+)" start="(\d+)" duration="(\d+)"([^>]*?)(/>|>(.*?)</Display>)', source, re.S):
        image, start, duration, attributes, _, keys = block.groups()
        local = time_ms - int(start)
        if not 0 <= local < int(duration):
            continue
        values = {}
        for parameter in set(re.findall(r'parameter="(\w+)"', keys or "")):
            points = sorted((int(t), float(v)) for v, t in re.findall(
                rf'<Key parameter="{parameter}" value="(-?[\d.]+)" time="(\d+)"/>', keys))
            values[parameter] = points[-1][1]
            for (t0, v0), (t1, v1) in zip(points, points[1:]):
                if t0 <= local <= t1:
                    values[parameter] = v0 + (v1 - v0) * (local - t0) / max(t1 - t0, 1)
                    break
            else:
                if local < points[0][0]:
                    values[parameter] = points[0][1]
        bitmap, sx, sy, sw, sh = images[image]
        if image == "0":
            continue  # [Da chiarire] icona finale
        file = bitmaps[bitmap].replace("\\", "/")
        url = f"../png/{file}.png"
        scale = 0.5  # file a metà risoluzione
        html.append(f"<div style='position:absolute;left:{values.get('x', 0)}px;top:{values.get('y', 0)}px;width:{sw}px;height:{sh}px;"
                    f"opacity:{values.get('alpha', 1):.3f};background:url({url}) -{sx}px -{sy}px/1024px 1024px'></div>")
    html.append("</div>")
    lines = re.findall(r'<Text time="(\d+)">(.*?)</Text>', scene, re.S)
    shown = [t for when, t in lines if int(when) <= time_ms]
    if shown:
        words, rows = shown[-1].strip().split(), [""]
        for word in words:  # [Letto] 0x001e0430: larghezza di 800
            trial = (rows[-1] + " " + word).strip()
            if battle.measure(trial, "font_system") > 800:
                rows.append(word)
            else:
                rows[-1] = trial
        for index, row in enumerate(rows):
            battle.text(html, row, 512, 652 + 20 * index, "center", "font_system")  # [Letto] textx/texty
    return html


def main():
    name, time_ms = sys.argv[1], int(sys.argv[2])
    out = Path("analysis/ui/cutscene.html")
    out.write_text("\n".join(render(name, time_ms)) + "</div>", encoding="utf-8")
    print("scritto", out.resolve())


if __name__ == "__main__":
    main()
