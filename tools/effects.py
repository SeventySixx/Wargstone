"""Riproduttore degli effetti di `Assets/Effects` (formato in docs/analysis/ui.md, sezione Effetti).

Uso: py -3.11 tools/effects.py            scrive analysis/ui/effects.html (tutti gli effetti, in ciclo)
     py -3.11 tools/effects.py NOME...    solo gli effetti indicati

Ogni effetto ha `Initialize` (valore iniziale di un parametro) e `Animate` (valore raggiunto al tempo assoluto `time`,
interpolato in modo lineare dal punto precedente), più `Child` (altri effetti o particelle, con ritardo e posizione).
I parametri sono: source_x/y/w/h (ritaglio di `bitmap`), dest_x/y/w/h (rettangolo rispetto all'origine), alpha, rotation
(radianti, positivi in senso antiorario [Ipotesi], come l'anello del cursore) e color_r/g/b.
Non riprodotti: le particelle (`Assets/Particles`), il metodo `discrete` e i colori che cambiano nel tempo.
"""
import re
import sys
from pathlib import Path
from xml.etree import ElementTree

sys.path.insert(0, str(Path(__file__).parent))
from xml_binary import load, to_text  # noqa: E402

EFFECTS = Path("analysis/pak/Assets/Effects")
PARAMETERS = ("source_x", "source_y", "source_w", "source_h", "dest_x", "dest_y", "dest_w", "dest_h", "alpha", "rotation")


def read_effect(name):
    document = load(EFFECTS / f"{name}.xml")[0]
    return ElementTree.fromstring(to_text(next(c for c in document["children"] if isinstance(c, dict))))


def bitmap_file(identifier):
    """`bmp_skin_battlemisc` -> Skin_Battle_Misc.png (cartelle ps2 prima, come in battle_screen.image)."""
    key = identifier.removeprefix("bmp_").replace("_", "").lower()
    for folder in ("Assets/Skin/ps2", "Assets/Skin", "Assets/Graphics/ps2", "Assets/Graphics"):
        for path in Path(f"analysis/png/{folder}").glob("*.png"):
            if path.name.removesuffix(".png").removesuffix(".png").replace("_", "").lower() == key:
                return f"../png/{folder}/{path.name}"
    return None


def duration(name, seen=()):
    """Durata totale: la propria o quella che finisce per ultima fra i figli."""
    effect = read_effect(name)
    end = float(effect.get("duration"))
    for child in effect.findall("Child"):
        if child.get("type") == "effect" and child.get("name") not in seen:
            end = max(end, float(child.get("time")) + duration(child.get("name"), seen + (name,)))
    return end


def timeline(effect):
    """Per ogni parametro: punti (tempo, valore) con il valore iniziale a 0."""
    points = {p: [(0.0, None)] for p in PARAMETERS + ("color_r", "color_g", "color_b")}
    for init in effect.findall("Initialize"):
        points[init.get("parameter")][0] = (0.0, float(init.get("value")))
    for animate in effect.findall("Animate"):
        points[animate.get("parameter")].append((float(animate.get("time")), float(animate.get("value"))))
    return {p: sorted(v, key=lambda point: point[0]) for p, v in points.items()}


def value_at(points, time):
    """Interpolazione lineare; prima del primo punto vale il primo, dopo l'ultimo resta l'ultimo."""
    for (t0, v0), (t1, v1) in zip(points, points[1:]):
        if t0 <= time <= t1:
            return v1 if t1 == t0 else v0 + (v1 - v0) * (time - t0) / (t1 - t0)
    return points[-1][1]


def child_origin(line, child, age, ox, oy):
    """[Letto] 0x001b2510: un figlio `global` resta dove nasce (origine + dest del padre in quel momento + x, y); gli altri
    seguono il punto del padre senza lo scostamento."""
    fixed = child.get("position") == "global"
    moment = float(child.get("time")) if fixed else age
    dx, dy = ((value_at(line[p], moment) if line[p][0][1] is not None else 0) for p in ("dest_x", "dest_y"))
    extra = (float(child.get("x")), float(child.get("y"))) if fixed else (0, 0)
    return ox + dx + extra[0], oy + dy + extra[1]


def layers(name, start, ox, oy, cycle, out, counter, skipped, depth=0):
    """Aggiunge a `out` gli strati (div, regola @keyframes) dell'effetto `name` iniziato a `start` secondi."""
    effect = read_effect(name)
    length = float(effect.get("duration"))
    source = bitmap_file(effect.get("bitmap")) if effect.get("bitmap") else None
    line = timeline(effect)
    if source and all(line[p][0][1] is not None for p in PARAMETERS):
        counter[0] += 1
        ident = f"e{counter[0]}"
        eps = 0.001
        times = {0.0, cycle, start, start + length, start - eps, start + length + eps}
        times |= {start + t for p in PARAMETERS for t, _ in line[p]}
        frames = []
        for time in sorted(t for t in times if 0 <= t <= cycle):
            local = min(max(time - start, 0.0), length)
            v = {p: value_at(line[p], local) for p in PARAMETERS}
            opacity = v["alpha"] if start <= time <= start + length else 0  # fuori dalla vita: scatto a 0, senza sfumare
            dx, dy, dw, dh = v["dest_x"], v["dest_y"], v["dest_w"], v["dest_h"]
            sw, sh = v["source_w"], v["source_h"]
            frames.append(f"{time / cycle * 100:.3f}%{{opacity:{max(opacity, 0):.3f};transform:translate({dx + dw / 2:.2f}px,"
                          f"{dy + dh / 2:.2f}px) rotate({-v['rotation']:.4f}rad) translate({-dw / 2:.2f}px,{-dh / 2:.2f}px) "
                          f"scale({dw / sw:.4f},{dh / sh:.4f})}}")
        sx, sy = line["source_x"][0][1], line["source_y"][0][1]
        out.append((f"<div style='position:absolute;left:{ox}px;top:{oy}px;width:{line['source_w'][0][1]:.0f}px;"
                    f"height:{line['source_h'][0][1]:.0f}px;background:url({source}) -{sx:.0f}px -{sy:.0f}px;"
                    f"transform-origin:0 0;opacity:0;animation:{ident} {cycle:.2f}s linear infinite'></div>",
                    f"@keyframes {ident}{{{''.join(frames)}}}"))
    for child in effect.findall("Child"):
        if child.get("type") == "effect" and depth == 0:  # i figli di un figlio non partono
            layers(child.get("name"), start + float(child.get("time")),
                   *child_origin(line, child, float(child.get("time")), ox, oy), cycle, out, counter, skipped, 1)
        elif child.get("type") == "particle":
            skipped.append(child.get("name"))


def snapshot(name, elapsed, ox, oy, start=0.0, depth=0):
    """Gli strati (div) dell'effetto `name` nato `elapsed` secondi fa, con origine in (ox, oy): lo stato fermo a quell'istante,
    figli compresi (ritardo `time`, posizione `x`/`y`). Quelli fuori dalla loro vita non compaiono."""
    effect = read_effect(name)
    length = float(effect.get("duration"))
    source = bitmap_file(effect.get("bitmap")) if effect.get("bitmap") else None
    line = timeline(effect)
    divs = []
    local = elapsed - start
    if source and all(line[p][0][1] is not None for p in PARAMETERS) and 0 <= local <= length:
        v = {p: value_at(line[p], local) for p in PARAMETERS}
        dx, dy, dw, dh = v["dest_x"], v["dest_y"], v["dest_w"], v["dest_h"]
        sw, sh = v["source_w"], v["source_h"]
        if dw > 0 and dh > 0 and sw > 0 and sh > 0 and v["alpha"] > 0:
            divs.append(f"<div style='position:absolute;left:{ox}px;top:{oy}px;width:{line['source_w'][0][1]:.0f}px;"
                        f"height:{line['source_h'][0][1]:.0f}px;background:url({source}) "
                        f"-{line['source_x'][0][1]:.0f}px -{line['source_y'][0][1]:.0f}px;transform-origin:0 0;"
                        f"opacity:{min(v['alpha'], 1):.3f};transform:translate({dx + dw / 2:.2f}px,{dy + dh / 2:.2f}px) "
                        f"rotate({-v['rotation']:.4f}rad) translate({-dw / 2:.2f}px,{-dh / 2:.2f}px) "
                        f"scale({dw / sw:.4f},{dh / sh:.4f})'></div>")
    for child in effect.findall("Child"):
        born = float(child.get("time"))
        if child.get("type") == "effect" and depth == 0 and born <= local < born + float(child.get("duration")):
            divs += snapshot(child.get("name"), elapsed, *child_origin(line, child, local, ox, oy), start + born, 1)
    return divs


def page(names):
    cells, rules, counter = [], [], [0]
    for name in names:
        cycle = duration(name) + 0.8
        out, skipped = [], []
        layers(name, 0.0, 130, 130, cycle, out, counter, skipped)
        rules += [rule for _, rule in out]
        note = f" · particelle non riprodotte: {', '.join(sorted(set(skipped)))}" if skipped else ""
        cells.append(f"<div style='position:relative;width:260px;height:290px;background:#222;overflow:hidden'>"
                     f"<div style='position:absolute;left:129px;top:0;width:1px;height:260px;background:#444'></div>"
                     f"<div style='position:absolute;left:0;top:129px;width:260px;height:1px;background:#444'></div>"
                     f"{''.join(div for div, _ in out)}"
                     f"<div style='position:absolute;left:4px;top:262px;font:12px sans-serif;color:#ccc'>{name} "
                     f"({duration(name):.1f} s){note}</div></div>")
    return ("<!DOCTYPE html><meta charset='utf-8'><title>Effetti</title><style>" + "".join(rules) + "</style>"
            "<body style='margin:0;background:#000'><div style='display:flex;flex-wrap:wrap;gap:6px;padding:6px'>"
            + "".join(cells) + "</div>")


def main():
    names = sys.argv[1:] or sorted(p.stem for p in EFFECTS.glob("*.xml"))
    out = Path("analysis/ui/effects.html")
    out.parent.mkdir(parents=True, exist_ok=True)
    out.write_text(page(names), encoding="utf-8")
    print("scritto", out.resolve(), f"({len(names)} effetti)")


if __name__ == "__main__":
    main()
