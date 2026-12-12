"""Compone la schermata di battaglia in analysis/ui/battle.html con tabellone e pannelli letti da PCSX2.

Serve a confrontare a occhio la ricostruzione con il gioco (docs/analysis/ui.md). Richiede le immagini convertite in
analysis/png (tools/ps2_texture.py) e una battaglia in corso nell'emulatore. Va eseguito dalla radice del progetto.
"""
import base64
import functools
import json
import re
import math
import struct
import sys
from pathlib import Path

from pcsx2_watch_gold import DebugServer
from effects import snapshot as effect_snapshot
from xml_binary import load, to_text

GP = 0x2FD2F0
# Disposizione 4:3: Screens/ps2/GameMenu.xml (icon_grid, icon_gamechar1); passo delle celle da 0x001ad920.
GRID_X, GRID_Y = 312, 196
CELL = 50
RIGHT_PANEL_X = 724
SCALE = 1.0  # [Ipotesi] in 16:9 il tabellone è ingrandito di 73/50: celle da 73 (GameMenu_Wide.xml, pad_grid 584)
WIDE = False


def use_wide():
    """Disposizione larga: Screens/ps2/GameMenu_Wide.xml, tela 1228x768 (nelle coordinate locali del menu)."""
    global GRID_X, GRID_Y, CELL, RIGHT_PANEL_X, SCALE, WIDE
    GRID_X, GRID_Y, CELL, RIGHT_PANEL_X, SCALE, WIDE = 317, 86, 73, 928, 73 / 50, True


def gp_global(server, accessor):
    """L'indirizzo del singleton: il primo `lw rt, offset($gp)` dell'accessore."""
    code = server.read(accessor, 0x20)
    for i in range(0, len(code), 4):
        word = int.from_bytes(code[i:i + 4], "little")
        if word >> 26 == 0x23 and (word >> 21) & 31 == 28:
            offset = word & 0xFFFF
            return GP + offset - (0x10000 if offset & 0x8000 else 0)
    raise RuntimeError(f"singleton non trovato in {accessor:#x}")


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


def short(value):
    return value - 0x10000 if value & 0x8000 else value


def wide_string(server, address):
    """Stringa a 16 bit del gioco."""
    if not address:
        return ""
    text_ = []
    while len(text_) < 2048:
        codes = struct.unpack("<64H", server.read(address + 2 * len(text_), 128))
        if 0 in codes:
            text_ += codes[:codes.index(0)]
            break
        text_ += codes
    return "".join(map(chr, text_))


def table(server, singleton):
    """Primo campo del vettore tenuto da un singleton (`lw v0, offset($gp)` dell'accessore)."""
    return server.word(server.word(singleton))


def words(server, address, count):
    return list(struct.unpack(f"<{count}i", server.read(address, count * 4)))


def vector(server, address, stride):
    begin, end = words(server, address, 2)
    return [server.read(begin + i * stride, stride) for i in range((end - begin) // stride)]


def image(name):
    """Le immagini nelle cartelle ps2 sostituiscono le omonime ([Ipotesi])."""
    for folder in ("Assets/Skin/ps2", "Assets/Skin", "Assets/Graphics/ps2", "Assets/Graphics", "Assets/Portraits"):
        if Path(f"analysis/png/{folder}/{name}.png").exists():
            return f"../png/{folder}/{name}.png"
    raise FileNotFoundError(name)


def sprite(html, name, sx, sy, sw, sh, dx, dy, dw, dh, mirror=False, alpha=1.0):
    if sw <= 0 or sh <= 0 or dw <= 0 or dh <= 0:
        return
    scale_x = dw / sw
    if mirror:
        dx, scale_x = dx + dw, -scale_x
    html.append(f"<div style='position:absolute;left:{dx}px;top:{dy}px;width:{sw}px;height:{sh}px;opacity:{alpha};"
                f"background:url({image(name)}) -{sx}px -{sy}px;transform-origin:0 0;"
                f"transform:scale({scale_x},{dh / sh})'></div>")


def elements(node, name):
    """Gli elementi con quel nome, a qualunque profondità, come dizionari di attributi."""
    if node["name"] == name:
        yield dict(node["attributes"])
    for child in node["children"]:
        if isinstance(child, dict):
            yield from elements(child, name)


@functools.cache
def fonts():
    """I caratteri della lingua: nome -> file, colore e spostamento verticale (Italian/ps2/Font.xml). Quelli già in
    StartupFont.xml restano com'erano ([Verificata] in memoria: `font_button`, senza spostamento)."""
    return {entry["tag"]: entry for source in ("ps2/Font", "StartupFont")
            for entry in elements(load(f"analysis/pak/Italian/{source}.xml")[0], "Font")}


@functools.cache
def glyphs(file):
    """Descrizione e immagine di un carattere; la versione in `ps2/` sostituisce l'omonima."""
    for folder in ("Assets/Fonts/ps2", "Assets/Fonts"):
        source = Path(f"analysis/pak/{folder}/{file}.xml")
        if source.exists() and source.stat().st_size:
            table_ = {int(g["code"]): {k: int(v) for k, v in g.items()}
                      for g in elements(load(source)[0], "Glyph")}
            return table_, f"../png/{folder}/{file}.png.png"
    raise FileNotFoundError(file)


@functools.cache
def png_size(path):
    """Larghezza e altezza di un PNG (intestazione IHDR)."""
    return struct.unpack(">II", Path(path).read_bytes()[16:24])


def sheet_scale(table_, picture):
    """Dimensione logica dell'immagine di un carattere: se i glifi escono dall'immagine ([Verificato] `WC_Message`: glifi fino a
    x 1015, immagine 512x128) è memorizzata a metà risoluzione e va mostrata ingrandita della stessa scala."""
    width, height = png_size("analysis/" + picture.removeprefix("../"))
    scale = 1
    while max(g["x"] + g["width"] for g in table_.values()) > width * scale:
        scale *= 2
    return width * scale, height * scale


def measure(value, font):
    """[Letto] 0x0022cb10: larghezza di una riga, con il primo e l'ultimo segno contati a parte."""
    table_, _ = glyphs(fonts()[font]["file"].split(chr(92))[-1])
    chosen = [table_.get(32 if c == chr(0xA0) else ord(c), table_[ord("?")]) for c in str(value)]
    return sum(g["leading"] + g["trailing"] if i == 0 else
               g["width"] - g["leading"] if i == len(chosen) - 1 else g["trailing"] for i, g in enumerate(chosen))


def text(html, value, x, y, align="left", font="font_small", alpha=1.0):
    """[Letta] 0x0022ce78 (disegno) e 0x0022cb10 (larghezza): le lettere non vengono scalate. Il primo segno non
    arretra di `leading`, ma avanza di `leading + trailing`; gli altri arretrano di `leading` e avanzano di
    `trailing`; l'ultimo conta `width - leading`."""
    entry = fonts()[font]
    table_, picture = glyphs(entry["file"].split(chr(92))[-1])
    sheet = sheet_scale(table_, picture)
    chosen = [table_.get(32 if c == chr(0xA0) else ord(c), table_[ord("?")]) for c in str(value)]
    width = measure(value, font)
    pen = x - {"left": 0, "center": width >> 1, "right": width}[align]
    top = y + int(entry.get("yoffset", 0))
    colour = "".join(f"{int(entry[k]):02x}" for k in "rgb")
    for i, g in enumerate(chosen):
        left = pen - (g["leading"] if i else 0)
        html.append(f"<div style='position:absolute;left:{left}px;top:{top}px;width:{g['width']}px;"
                    f"height:{g['height']}px;background:url({picture}) -{g['x']}px -{g['y']}px/{sheet[0]}px {sheet[1]}px;"
                    f"filter:url(#c{colour});opacity:{alpha:.3f}'></div>")
        pen += g["trailing"] + (g["leading"] if i == 0 else 0)


def colour_filters():
    """Un filtro per colore: il colore del carattere moltiplica l'immagine."""
    colours = {"".join(f"{int(f[k]):02x}" for k in "rgb"): tuple(int(f[k]) / 255 for k in "rgb")
               for f in fonts().values()}
    return "<svg width='0' height='0' style='position:absolute'>" + "".join(
        f"<filter id='c{name}' color-interpolation-filters='sRGB'><feColorMatrix type='matrix' "
        f"values='{r:.3f} 0 0 0 0 0 {g:.3f} 0 0 0 0 0 {b:.3f} 0 0 0 0 0 1 0'/></filter>"
        for name, (r, g, b) in colours.items()) + "</svg>"


def italian(tag, name="GameText"):
    """Il testo italiano di una chiave, da un file estratto."""
    source = to_text(load(f"analysis/pak/Italian/{name}.xml")[0])
    match = re.search(rf'<Text tag="{re.escape(tag)}">([^<]*)</Text>', source)
    return match.group(1) if match else tag


def panel(server, html, side, record):
    """[Letta] 0x001a2a28. `record` è il combattente (0xa8 byte), il personaggio è il suo primo campo."""
    x, y = (50, RIGHT_PANEL_X)[side], 50  # icon_gamechar0/1
    if WIDE:
        return wide_panel(server, html, side, record, x, y)
    fields = struct.unpack("<42I", record)
    character, human = fields[0], record[0x10] != 0
    values = words(server, character, 0x1AE // 4 + 1)
    life, mana, xp, gold = values[0x14 // 4], values[0x18 // 4:0x28 // 4], values[0x10 // 4], values[0x28 // 4]
    max_life, level, max_mana = values[0x50 // 4], values[0x54 // 4], values[0x70 // 4:0x80 // 4]

    # nome, classe e livello verso il centro dello schermo
    tx, align = (x + 255, "left") if side == 0 else (x - 8, "right")
    text(html, wide_string(server, values[1]), tx, y - 3, align, "font_system")
    if human:  # nome della classe: tabella delle professioni, indice a +0x1ac
        index = short(values[0x1AC // 4] & 0xFFFF)
        entry = table(server, GP - 0x7740) + index * 0x174
        text(html, italian(wide_string(server, server.word(entry)), "StandardProfessionsText"), tx, y + 30, align)
    text(html, f"Livello: {level}", tx, y + (55 if human else 35), align)

    portrait = wide_string(server, values[2]).split(chr(92))[-1]  # percorso del file, nel personaggio a +0x08
    if portrait:
        sprite(html, portrait, 0, 0, 256, 256, x + 6, y + 21, 120, 120, mirror=side == 1)

    # effetti di stato: quattro per riga, le righe salgono; l'icona pulsa da 17 a 31 pixel, 2 ogni 50 ms ([Ipotesi]
    # l'unità di tempo), allargandosi intorno al centro
    html.append("<style>@keyframes pulse{from{transform:translate(-1px,-1px) scale(1.133)}"
                "to{transform:translate(-8px,-8px) scale(2.067)}}</style>")
    effects = table(server, GP - 0x75A0)
    for i, entry in enumerate(vector(server, record_address(server, side) + 0x58, 8)[:16]):
        icon = server.word(effects + struct.unpack("<I", entry[:4])[0] * 0x24 + 0x14)
        html.append(f"<div style='position:absolute;left:{x + 9 + i % 4 * 26}px;top:{y + 115 - i // 4 * 26}px;"
                    f"width:15px;height:15px;background:url({image('StatusEffects.png')}) -{icon % 16 * 16}px "
                    f"-{icon // 16 * 16}px;transform-origin:0 0;"
                    f"animation:pulse 350ms steps(7) infinite alternate'></div>")

    sprite(html, "Skin_Battle_Misc.png", 0, 59, life * 172 // max_life, 15, x + 5, y, life * 242 // max_life, 19)
    text(html, f"{life} di {max_life}", x + 127, y - 4, "center")

    # quattro colonne di mana: capienza e contenuto, in scala sulla capienza più alta
    top = max(max_mana)
    for i in range(4):
        for source, amount in ((i * 21, max_mana[i]), (84 + i * 21, mana[i])):
            height = amount * 76 // top
            sprite(html, "Skin_Battle_Misc.png", source, 0, 14, 58, x + 133 + 30 * i, y + 97 - height, 22, height)
        text(html, mana[i], x + 144 + 30 * i, y + 120, "center")

    nx, align = (x + 285, "left") if side == 0 else (x - 38, "right")
    text(html, gold, nx, y + 79, align, font="font_gold")
    text(html, xp, nx, y + 108, align, font="font_xp")

    items = table(server, GP - 0x77F8)
    for slot, index in enumerate(values[0x88 // 4:0x98 // 4]):
        if index >= 0:
            icon = short(server.word(items + index * 0x28 + 0xC) & 0xFFFF)
            sprite(html, "Items.png", icon % 10 * 50, icon // 10 * 50, 50, 50,
                   x + 70 + slot % 2 * 62, y + 153 + slot // 2 * 62, 48, 48)

    for i, resistance in enumerate(struct.unpack("<4i", record[0x84:0x94])):
        if resistance >= 0:
            sprite(html, "Skin_Dialogs_Character.png", 276 + 35 * i, 193, 34, 36, x + 11 + 60 * i, y + 279, 50, 40)
            text(html, f"{min(resistance, 100)}%", x + 36 + 60 * i, y + 284, "center")

    # incantesimi
    own = set()  # incantesimi propri: lista a +0xd0 (12 byte: codice, dati, e 0 al terzo campo)
    if human:
        own = {entry[:4] for entry in vector(server, character + 0xD0, 12) if entry[8:12] == bytes(4)}
    spells = table(server, GP - 0x75E8)
    recharge = words(server, record_address(server, side) + 0x38, 1)[0]
    waiting = words(server, record_address(server, side) + 0x48, 1)[0]
    turn_side = current_side(server)
    pool = values[0x60 // 4:0x70 // 4]
    for i, entry in enumerate(vector(server, record_address(server, side) + 0x28, 4)):
        spell = spells + struct.unpack("<I", entry)[0] * 0x30
        costs = struct.unpack("<4h", server.read(spell + 0x10, 8))
        if human and server.read(spell, 4) not in own:  # [Letta] 0x001a0948: la metà in più
            costs = tuple(cost + cost // 2 for cost in costs)
        row_x, row_y = x + 12, y + 322 + 50 * i
        left = server.word(waiting + 4 * i) if waiting else 0
        # il confronto segue l'ordine di 0x001a3bfc: +0x60, +0x64, +0x68, +0x6c
        ready = turn_side == side and human and record[0x11] and record[0x14] and left <= 0 and all(
            have >= cost for have, cost in zip(pool, costs))
        sprite(html, "Skin_Dialogs_Character.png", 95, 302 if ready else 378, 178, 37, row_x, row_y, 228, 42,
               alpha=0.25 if left > 0 else 1.0)
        if left > 0:  # barra della ricarica, che nel pannello di destra cresce da destra
            total = server.word(recharge + 4 * i)
            done = total - (left - 1)
            width, drawn = done * 178 // (total + 1), done * 228 // (total + 1)
            sprite(html, "Skin_Dialogs_Character.png", 273 - width if side else 95, 378, width, 37,
                   row_x + 228 - drawn if side else row_x, row_y, drawn, 42)
        text(html, wide_string(server, server.word(spell + 4)), x + 126, row_y - 4, "center", "font_system")
        for element, cost in enumerate(costs):
            if cost > 0:
                sprite(html, "Skin_Dialogs_Character.png", 494, 193 + 19 * element, 18, 18,
                       x + 21 + 55 * element, row_y + 25, 16, 14)
                text(html, cost, x + 41 + 55 * element, row_y + 18)
        if left > 0:
            sprite(html, "Hourglass.png", 0, 0, 30, 38, row_x - 28 if side else row_x + 219, row_y + 4, 38, 30)


def wide_panel(server, html, side, record, x, y):
    """[Ipotesi] Pannello nella disposizione larga: il codice PS2 non lo prevede, le posizioni sono dedotte dalle
    caselle già disegnate in `Skin_WideBackdrop_Battle` (stesse per i due lati, in coordinate relative a x, y)."""
    fields = struct.unpack("<42I", record)
    character, human = fields[0], record[0x10] != 0
    values = words(server, character, 0x1AE // 4 + 1)
    life, mana, xp, gold = values[0x14 // 4], values[0x18 // 4:0x28 // 4], values[0x10 // 4], values[0x28 // 4]
    max_life, level, max_mana = values[0x50 // 4], values[0x54 // 4], values[0x70 // 4:0x80 // 4]

    # fascia del nome (50..297, y 50..75): nome a sinistra, livello a destra; la classe non ha un posto dedotto
    text(html, wide_string(server, values[1]), x + 8, y - 3, "left", "font_system")
    text(html, f"Livello: {level}", x + 242, y - 3, "right")

    portrait = wide_string(server, values[2]).split(chr(92))[-1]
    if portrait:  # riquadro della fiamma: 156x156 a (92, 52)
        sprite(html, portrait, 0, 0, 256, 256, x + 92, y + 52, 156, 156, mirror=side == 1)

    html.append("<style>@keyframes pulse{from{transform:translate(-1px,-1px) scale(1.133)}"
                "to{transform:translate(-8px,-8px) scale(2.067)}}</style>")
    effects = table(server, GP - 0x75A0)
    for i, entry in enumerate(vector(server, record_address(server, side) + 0x58, 8)[:16]):  # sopra il ritratto
        icon = server.word(effects + struct.unpack("<I", entry[:4])[0] * 0x24 + 0x14)
        html.append(f"<div style='position:absolute;left:{x + 96 + i % 4 * 26}px;top:{y + 191 - i // 4 * 26}px;"
                    f"width:15px;height:15px;background:url({image('StatusEffects.png')}) -{icon % 16 * 16}px "
                    f"-{icon // 16 * 16}px;transform-origin:0 0;"
                    f"animation:pulse 350ms steps(7) infinite alternate'></div>")

    # vita: barra a (2, 27), 244x18, e testo nel riquadro `icon_enemylifepts` (x, 75, 250x23)
    sprite(html, "Skin_Battle_Misc.png", 0, 59, life * 172 // max_life, 15, x + 2, y + 27, life * 244 // max_life, 18)
    text(html, f"{life} di {max_life}", x + 125, y + 21, "center")

    # oro e punti: le icone sono già nel fondo (centro a x 42, y 67 e 93); i numeri vanno sotto
    text(html, gold, x + 42, y + 74, "center", font="font_gold")
    text(html, xp, x + 42, y + 100, "center", font="font_xp")

    items = table(server, GP - 0x77F8)
    for slot, index in enumerate(values[0x88 // 4:0x98 // 4]):  # quattro caselle da 37 a (2|45, 127|170)
        if index >= 0:
            icon = short(server.word(items + index * 0x28 + 0xC) & 0xFFFF)
            sprite(html, "Items.png", icon % 10 * 50, icon // 10 * 50, 50, 50,
                   x + 2 + slot % 2 * 43, y + 127 + slot // 2 * 43, 37, 37)

    # barre del mana: pallini già nel fondo a x 90, y 227 + 25 * i; barra scura (capienza) e chiara (contenuto)
    top = max(max_mana)
    for i in range(4):
        for source, amount in ((462, max_mana[i]), (477, mana[i])):
            width = amount * 110 // top
            if width:
                sprite(html, "Skin_Battle_Misc.png", 203 + 59 * i, source, 57 * width // 110, 14,
                       x + 110, y + 220 + 25 * i, width, 14)
        text(html, mana[i], x + 235, y + 217 + 25 * i, "center")

    # resistenze: griglia 2x2 nella zona vuota a sinistra
    for i, resistance in enumerate(struct.unpack("<4i", record[0x84:0x94])):
        if resistance >= 0:
            bx, by = x + 4 + i % 2 * 38, y + 218 + i // 2 * 50
            sprite(html, "Skin_Dialogs_Character.png", 276 + 35 * i, 193, 34, 36, bx, by, 34, 34)
            text(html, f"{min(resistance, 100)}%", bx + 17, by + 8, "center")
    spells(server, html, side, record, x, y, human, character, values)


def spells(server, html, side, record, x, y, human, character, values):
    """Elenco degli incantesimi (stesse posizioni che in 4:3: righe da 50 a partire da y + 322)."""
    own = set()
    if human:
        own = {entry[:4] for entry in vector(server, character + 0xD0, 12) if entry[8:12] == bytes(4)}
    spell_table = table(server, GP - 0x75E8)
    recharge = words(server, record_address(server, side) + 0x38, 1)[0]
    waiting = words(server, record_address(server, side) + 0x48, 1)[0]
    turn_side = current_side(server)
    pool = values[0x60 // 4:0x70 // 4]
    for i, entry in enumerate(vector(server, record_address(server, side) + 0x28, 4)):
        spell = spell_table + struct.unpack("<I", entry)[0] * 0x30
        costs = struct.unpack("<4h", server.read(spell + 0x10, 8))
        if human and server.read(spell, 4) not in own:
            costs = tuple(cost + cost // 2 for cost in costs)
        row_x, row_y = x + 12, y + 322 + 50 * i
        left = server.word(waiting + 4 * i) if waiting else 0
        ready = turn_side == side and human and record[0x11] and record[0x14] and left <= 0 and all(
            have >= cost for have, cost in zip(pool, costs))
        sprite(html, "Skin_Dialogs_Character.png", 95, 302 if ready else 378, 178, 37, row_x, row_y, 228, 42,
               alpha=0.25 if left > 0 else 1.0)
        text(html, wide_string(server, server.word(spell + 4)), x + 126, row_y - 4, "center", "font_system")
        for element, cost in enumerate(costs):
            if cost > 0:
                sprite(html, "Skin_Dialogs_Character.png", 494, 193 + 19 * element, 18, 18,
                       x + 21 + 55 * element, row_y + 25, 16, 14)
                text(html, cost, x + 41 + 55 * element, row_y + 18)


# titolo dello scontro per tipo ([Letta] 0x00110918); le missioni e gli altri tipi usano un nome proprio, non gestito
BATTLE_TITLES = {2: "[ENCOUNTER]", 4: "[MPBATTLE]", 6: "[SIEGE]", 7: "[TRAINMOUNTS]", 8: "[CAPTURERUNE]",
                 9: "[TUTORIAL]"}


def animation(html, number, name, frames, size, drawn, x, y, millis):
    """Un'animazione di `UserGraphic`: `frames` sono gli angoli in alto a sinistra dei fotogrammi."""
    steps = " ".join(f"{100 * i / len(frames):.2f}%{{background-position:-{fx}px -{fy}px}}"
                     for i, (fx, fy) in enumerate(frames))
    html.append(f"<style>@keyframes a{number}{{{steps}}}</style>"
                f"<div style='position:absolute;left:{x}px;top:{y}px;width:{size}px;height:{size}px;"
                f"background-image:url({image(name)});transform-origin:0 0;transform:scale({drawn / size});"
                f"animation:a{number} {len(frames) * millis}ms step-end infinite'></div>")


def turn_marker(server, html):
    """Segnalino del turno ([Letta] 0x00114000). Va sopra particelle e messaggi: il gioco disegna i widget di
    `Screens/ps2/GameMenu.xml` dall'ultimo al primo ([Ipotesi], confermata dallo screenshot di inizio battaglia)."""
    side = current_side(server)
    left = (393, 506)[side]
    glow = [(216 + 65 * i, 216) for i in (0, 1, 2, 3, 2, 1)]  # anim_shieldglow
    if not WIDE:  # [Da chiarire] dove lo mette il codice nella disposizione larga
        animation(html, 0, "Skin_Gems_Grid.png", glow, 64, 128, left, 72, 150)
        shield = [(173 + 33 * i, 33 * side) for i in range(9)]  # anim_shieldgreen o anim_shieldred
        animation(html, 1, "Skin_Battle_Misc.png", shield, 32, 32, left + 48, 120, 90)


def surroundings(server, html):
    """Turni da saltare, titolo, numero del turno (o testo di avvio) e tasti L1/R1."""
    turns = server.word(gp_global(server, 0x183E18))
    for player, x in enumerate((110, 996) if WIDE else (56, 728)):
        missed = server.word(turns + 0x10 + 4 * player)
        if 0 < missed <= 5:
            sprite(html, "Skin_Battle_Misc.png", 0, 74 + 25 * (missed - 1), 90, 24, x, 45 if WIDE else 71, 90, 24)

    kind = server.word(server.word(gp_global(server, 0x165AB8)))
    if kind in BATTLE_TITLES:
        text(html, italian(BATTLE_TITLES[kind]), 614 if WIDE else 512, 38 if WIDE else 618, "center", "font_button")
    # [Letto] 0x0011128c..0x001113dc: al turno 0 `[STARTINGGAME]`; con `+0x84` del menu (scelta del bersaglio di un
    # incantesimo, [Ipotesi]) il suggerimento per annullare; altrimenti `[TURNN]`
    turn = server.word(turns + 0x28)
    if turn == 0:
        line = italian("[STARTINGGAME]")
    elif server.word(0x2F9098 + 0x84):
        line = italian("[RCLICKCANCELSPELL_GP]")
    else:
        line = italian("[TURNN]").replace("%d", str(turn))
    text(html, line,
         614 if WIDE else 512, 692 if WIDE else 654, "center")
    buttons = ((285, 166), (880, 205)) if WIDE else ((310, 166), (682, 205))
    for x, source in buttons:  # in 16:9 le icone sono 62x28
        sprite(html, "Skin_Gamepad.png", source, 56, 37, 29, x, 710 if WIDE else 686, 62 if WIDE else 37, 28 if WIDE else 29)


def selection(server):
    """Stato, gemma scelta (0 o 1) e direzione ([Letta] 0x0010f8c0 e 0x0010f930). Gestito solo il caso della battaglia,
    con il byte +0xa del blocco a 0x002f9098."""
    base = 0x2F9098
    if not server.read(base + 0xA, 1)[0]:
        return 0, 0, -1
    chosen = server.read(base + 0x121, 1)[0]
    return server.word(base + 0x10C), chosen, words(server, base + 0x134, 1)[0] if chosen else -1


def tint_filter():
    """[Letta] 0x001add88: rosso, verde e blu che moltiplicano l'anello, mossi a ogni fotogramma (50 al secondo,
    [Ipotesi]) e invertiti fuori da 50..240. Valori iniziali e passi sono quelli del programma (0x002f60d8)."""
    values, steps, frames = [145, 60, 230], [-2, 5, -5], []
    for _ in range(380):  # il ciclo comune dei tre canali
        for channel in range(3):
            values[channel] += steps[channel]
            if not 50 <= values[channel] <= 240:
                steps[channel] = -steps[channel]
        red, green, blue = (value / 255 for value in values)
        frames.append(f"{red:.2f} 0 0 0 0 0 {green:.2f} 0 0 0 0 0 {blue:.2f} 0 0 0 0 0 1 0")
    return ("<svg width='0' height='0' style='position:absolute'><filter id='tint' color-interpolation-filters='sRGB'>"
            f"<feColorMatrix type='matrix' values='{frames[0]}'><animate attributeName='values' dur='7.6s' "
            f"repeatCount='indefinite' calcMode='discrete' values='{';'.join(frames)}'/></feColorMatrix></filter></svg>")


def cursor(server, html, cells):
    """[Letta] 0x001ad920: anello sulla cella segnata (byte +4), che gira di 1,05 radianti al secondo."""
    marked = [(c, r) for c in range(8) for r in range(9) if cells[c * 72 + r * 8 + 4]]
    if not marked:
        return
    column, row = marked[-1]  # il gioco disegna l'ultima nell'ordine di scansione
    x, y = GRID_X + column * CELL + SCALE, GRID_Y + (row - 1) * CELL + SCALE
    state, chosen, direction = selection(server)
    picking = state in (1, 6)  # gemma scelta: gira al doppio e va dal verde al blu
    turns = server.word(gp_global(server, 0x183E18))
    active = server.read(record_address(server, server.word(turns + 4 * server.word(turns + 0x24))) + 0x11, 1)[0]
    html.append("<style>@keyframes spin{to{transform:rotate(-360deg)}}</style>" + (tint_filter() if picking else ""))
    spin = f"spin {2.99 if picking else 5.98}s linear infinite"
    look = "filter:url(#tint);" if picking else ""
    if not active:
        look = "opacity:.4;filter:grayscale(1);"
    html.append(f"<div style='position:absolute;left:{x - 19 * SCALE}px;top:{y - 19 * SCALE}px;width:128px;height:128px;"
                f"transform-origin:0 0;transform:scale({.6875 * SCALE})'><div style='width:128px;height:128px;"
                f"background:url({image('Skin_Battle_Misc.png')}) -220px -74px;{look}animation:{spin}'></div></div>")
    if chosen and 0 <= direction <= 3:  # freccia verso la gemma da scambiare: su, sinistra, giù, destra
        dx, dy = ((20, -32), (-32, 20), (20, 72), (72, 20))[direction]
        html.append(f"<div style='position:absolute;left:{x + dx}px;top:{y + dy}px;width:32px;height:32px;"
                    f"background:url({image('Skin_Battle_Misc.png')}) -480px 0;transform:rotate({-90 * direction}deg)'>"
                    f"</div>")


def live_effects(server, html):
    """[Letto + Verificato in gioco] Effetti vivi (`Assets/Effects`): sistema `0x002f6148` (`0x001b1500`), istanze da 0x24 byte a
    `+0x10..+0x14` ([Verificato] 5 voci con definizioni `SwapGemAI`, `SwapGem`, `MoveGemAI_1`): `+0` attiva, `+4` definizione (nome
    UTF-16 a `+0`; 48 definizioni da 0x158 byte a `+0`), `+8` nascita (ms), `+0xc/+0x10` posizione, relativa alla griglia
    (`0x001ad8a8`: x = colonna*50+25, y = riga*50-25). Lanciati da `0x001b1c78`: `SpellSelectGem0` alla scelta (0x00112970),
    `SpellSelectGem0` e `SpellSelectGem1` allo scambio (0x001138a8), `SpellDeselectGem` all'annullamento, `MoveGemAI_0/1` per
    la mossa del nemico (0x001aa1d8). Si mostra lo stato a `ora - nascita`. [Da chiarire] se tutti gli effetti usano la
    griglia come origine."""
    now = server.word(0x318E48)
    system = server.word(0x2F6148)
    for entry in vector(server, system + 0x10, 0x24):
        if not entry[0]:
            continue
        definition, born, x, y = struct.unpack_from("<Iiii", entry, 4)
        name = wide_string(server, server.word(definition))
        if not name or not (Path("analysis/pak/Assets/Effects") / f"{name}.xml").exists():
            continue
        elapsed = (now - born) / 1000
        layers = effect_snapshot(name, elapsed, GRID_X + x, GRID_Y + y)
        html.extend(layers)
        if layers:
            print(f"effetto {name} a {elapsed:.2f} s in ({x}, {y})")


BOLT_GROUPS = (2, 1, 1, 0, 0)  # [Letto] 0x002c03b8: tipo di striscia di ognuna delle 5 spezzate di una saetta
BOLT_STRIPS = {0: lambda v: (438 + 11 * v, 312, 10), 1: lambda v: (350 + 21 * v, 312, 20),
               2: lambda v: (350 + 33 * v, 231, 32)}  # [Letto] 0x00115800: x, y, larghezza (altezza 80) in Skin_Buttons_Misc (`bmp_skin_buttmisc`)


def toward_zero(value, divisor):
    """Divisione intera del C (verso zero)."""
    return int(value / divisor)


def bolt_segment(html, kind, a, b, colour, variant):
    """[Letto + Verificato in gioco] 0x00115800: striscia verticale `kind` (variante 0..3) lunga 1,4 volte il segmento,
    con l'angolo di pi/2 - atan2(ay - by, ax - bx) (rotazione antioraria, come nel motore) attorno al centro, a
    `a + 0,3 (b - a)` (angolo in alto a sinistra a + dx/2 - larghezza/2 - dx/5, verificato su A = (437, 221),
    B = (372, 205): posizione (402, 176), lunghezza 93, angolo 1,329). Il colore ARGB dello strato moltiplica la striscia
    e la sua opacità, con 255 = neutro ([Verificato] misurato sui pixel; filtro `bolt<colore>` di `lightning`)."""
    (ax, ay), (bx, by) = a, b
    sx, sy, width = BOLT_STRIPS[kind](variant)
    length = int(1.4 * math.hypot(ax - bx, ay - by))
    if length <= 0:
        return
    left = ax + toward_zero(bx - ax, 2) - (width >> 1) - toward_zero(bx - ax, 5)
    top = ay + toward_zero(by - ay, 2) - 40 - toward_zero(by - ay, 5)
    angle = math.pi / 2 - math.atan2(ay - by, ax - bx)
    scale = length / 80
    html.append(f"<div style='position:absolute;left:{left}px;top:{top}px;width:{width}px;height:{length}px;"
                f"background:url({image('Skin_Buttons_Misc.png')}) -{sx}px -{sy * scale:.2f}px/512px {512 * scale:.2f}px;"
                f"transform:rotate({-angle:.4f}rad);filter:url(#bolt{colour:08x})'></div>")


def lightning(server, html):
    """[Letto] Saette (`Lightning`, tipo 6) a `GameMenu+0x44..+0x48`, voci da 0x228 byte: +4 tipo, +8..+0x14 partenza e
    arrivo, +0x20/+0x24 nascita e fine (500 ms), +0x28 cinque spezzate da 24 punti (x, y a 16 bit, 0x60 byte l'una),
    +0x208 numero di punti, +0x20c cinque colori. Ogni 60 ms il gioco sposta di nuovo i punti intermedi (0x00115440) e
    ogni frame disegna ogni segmento con una variante a caso. Gli altri tipi (0..5, `Message<Colore>`) sono emettitori
    di particelle che seguono il percorso: non sono disegnati qui."""
    variant = 0
    for entry in vector(server, 0x2F9098 + 0x44, 0x228):
        if struct.unpack_from("<i", entry, 4)[0] != 6:
            continue
        count = struct.unpack_from("<i", entry, 0x208)[0]
        colours = struct.unpack_from("<5I", entry, 0x20C)
        for colour in set(colours):
            alpha, red, green, blue = (((colour >> shift) & 0xFF) / 255 for shift in (24, 16, 8, 0))
            html.append(f"<svg width='0' height='0' style='position:absolute'><filter id='bolt{colour:08x}' "
                        "color-interpolation-filters='sRGB'><feColorMatrix type='matrix' values='"
                        f"{red:.3f} 0 0 0 0 0 {green:.3f} 0 0 0 0 0 {blue:.3f} 0 0 0 0 0 {alpha:.3f} 0'/></filter></svg>")
        for group, kind in enumerate(BOLT_GROUPS):
            values = struct.unpack_from("<48h", entry, 0x28 + 0x60 * group)
            points = list(zip(values[0::2], values[1::2]))[:count]
            for i in range(len(points) - 1):
                bolt_segment(html, kind, points[i], points[i + 1], colours[group], variant & 3)
                variant += 1


MESSAGE_FONTS = ("font_msg_red", "font_msg_yellow", "font_msg_green", "font_msg_cyan", "font_msg_purple",
                 "font_msg_orange", "font_msg_white")  # [Letta] 0x00116ea8: indice del colore -> carattere


def minigame_messages(server, html, *_):
    """[Letto] 0x0010f250 (`img_tmsg`): in battaglia (flag 0x002f90a2) la lista di GameMenu, altrimenti quella del gioco degli incantesimi
    (flag 0x002f9eb2, menu 0x002f9ea8, +0x7c, `Messages_Spell`) o degli oggetti, la forgia (flag 0x002f93da, menu 0x002f93d0, +0x58, `Messages_Item`); stesse voci da 0x34 byte;
    immagini `Messages_Item.png` (forgia, [Verificato] sul testo della fascia «5 di un tipo») e `Messages_Spell.png` ([Ipotesi] per lo studio degli incantesimi), non `Messages.png`; fasce come in battaglia (tipi 1, 2, 3, 6) e 0xb (oggetti) / 0xc (incantesimi) = (0, 300, 512, 100)."""
    if server.read(0x2F90A2, 1)[0]:
        messages(server, html)
    elif server.read(0x2F9EB2, 1)[0]:
        messages(server, html, 0x2F9EA8 + 0x7C, {**BANNERS, 0xB: (0, 300, 512, 100)}, "Messages_Spell")
    elif server.read(0x2F93DA, 1)[0]:
        messages(server, html, 0x2F93D0 + 0x58, {**BANNERS, 0xC: (0, 300, 512, 100)}, "Messages_Item")


def messages(server, html, where=0x2F9098 + 0x54, banners=None, sheet="Messages"):
    """[Letto] Messaggi di testo («+4», «Turno extra»...): lista di GameMenu (`0x002f9098`) a `+0x54..+0x58`, voci da 0x34
    byte, riempite da 0x00115d10 e mosse da 0x00116be8; disegnate da 0x00116fc0 (tipo 0) con 0x002296e8(carattere, x, y,
    testo, trasparenza). Voce: +0 tipo, +4 testo, +8 colore, +0x1c/+0x20 posizione attuale (x = CENTRO del testo, y = alto; [Verificato] su
    «Ululato» a x = 512), +0x2c trasparenza 0..255, resa come valore/255. Durano 2,6 s: scendono di 80 punti («+N») o salgono, e dalla metà si
    dissolvono. Tipi 1..10 (fasce e cerchi): `banner` e `resisted` (0x00116498 li crea nella stessa lista)."""
    banners = banners or BANNERS
    for entry in vector(server, where, 0x34):
        kind, string, colour = struct.unpack_from("<iIi", entry, 0)
        x, y, alpha = struct.unpack_from("<2i", entry, 0x1C) + struct.unpack_from("<i", entry, 0x2C)
        opacity = alpha / 255  # [Verificato] misurato sui pixel (testi «+N», fasce e cerchi): non il doppio del GS
        if kind == 0 and 0 <= colour < len(MESSAGE_FONTS):
            text(html, wide_string(server, string), x, y, "center", MESSAGE_FONTS[colour], opacity)
        elif kind in banners:
            banner(html, kind, x, y, opacity, banners, sheet)
        elif kind in RESIST_RINGS:
            resisted(html, kind, x, y, alpha, opacity)


# [Letto] 0x00116fc0: tipo -> ritaglio (x, y, larghezza, altezza) di `bmp_messages` (English\Messages.png, qui Italian\Messages.png);
# la fascia è disegnata larga quanto il ritaglio (0x00117488) e centrata sulla posizione della voce.
BANNERS = {1: (0, 0, 512, 100), 2: (0, 100, 512, 100), 3: (0, 200, 512, 100), 4: (0, 300, 244, 100),
           5: (244, 300, 268, 100), 6: (0, 400, 512, 100)}
BANNER_TEXTS = {1: "Prosciuga-Mana / Mosse esaurite", 2: "4 di un tipo", 3: "5 di un tipo", 4: "Comincia tu",
                5: "Comincia il nemico", 6: "Sforzo eroico"}  # [Verificato] guardando l'immagine italiana
# tipi 7..10: cerchio magico di `bmp_resistspell` (Assets\Graphics\ResistMessage.png, 256x256 ciascuno) e testo
# `[SPELLRESISTED]` con il carattere del colore: verde, rosso, giallo, ciano
RESIST_RINGS = {7: (0, 0, "font_msg_green"), 8: (256, 0, "font_msg_red"), 9: (0, 256, "font_msg_yellow"),
                10: (256, 256, "font_msg_cyan")}


def banner(html, kind, x, y, opacity, banners=None, sheet="Messages"):
    """Fascia di testo (tipi 1..6): ritaglio di Messages.png, larghezza e altezza del ritaglio, centrata su (x, y)."""
    sx, sy, width, height = (banners or BANNERS)[kind]
    html.append(f"<div style='position:absolute;left:{x - width // 2}px;top:{y - height // 2}px;width:{width}px;"
                f"height:{height}px;opacity:{opacity:.3f};background:url(../png/Italian/{sheet}.png.png) -{sx}px -{sy}px'>"
                "</div>")


def resisted(html, kind, x, y, alpha, opacity):
    """[Letto] 0x00116fc0 e 0x00117488 (tipi 7..10): il cerchio ha lato `512 - trasparenza` (cresce mentre si dissolve:
    la dissolvenza parte subito, `+0x30` = nascita) e ruota di `trasparenza/255` radianti (antiorari); sotto il cerchio,
    centrato, `[SPELLRESISTED]` con la stessa trasparenza. [Verificato] il tipo 8 contro uno screenshot."""
    sx, sy, font = RESIST_RINGS[kind]
    side = 512 - alpha
    html.append(f"<div style='position:absolute;left:{x - side / 2}px;top:{y - side / 2}px;width:{side}px;height:{side}px;"
                f"opacity:{opacity:.3f};transform:rotate({-alpha / 255:.4f}rad);background:url(../png/Assets/Graphics/"
                f"ResistMessage.png.png) -{sx * side / 256}px -{sy * side / 256}px/{512 * side / 256}px "
                f"{512 * side / 256}px'></div>")
    label = italian("[SPELLRESISTED]")
    table_, _ = glyphs(fonts()[font]["file"].split(chr(92))[-1])
    height = max(table_.get(ord(c), table_[ord("?")])["height"] for c in label)
    text(html, label, x, y - height // 2, "center", font, opacity)


PARTICLES = 0x318E50  # sistema di particelle ([Letto] 0x0020d660, 0x0020c9a0, 0x001e6dc8)
PARTICLE_SCRIPT = """
const Q = __QUADS__, TEX = __TEX__;
function draw(canvas, additive) {
  const gl = canvas.getContext('webgl', { premultipliedAlpha: false, antialias: false });
  const prog = gl.createProgram();
  for (const [type, src] of [[gl.VERTEX_SHADER, 'attribute vec2 a;attribute vec2 u;attribute vec4 c;varying vec2 vu;varying vec4 vc;void main(){vu=u;vc=c;gl_Position=vec4(a.x/512.0-1.0,1.0-a.y/384.0,0.0,1.0);}'],
      [gl.FRAGMENT_SHADER, 'precision mediump float;uniform sampler2D t;varying vec2 vu;varying vec4 vc;void main(){vec4 x=texture2D(t,vu)*vc;gl_FragColor=clamp(x,0.0,1.0);}']]) {
    const sh = gl.createShader(type); gl.shaderSource(sh, src); gl.compileShader(sh); gl.attachShader(prog, sh); }
  gl.linkProgram(prog); gl.useProgram(prog);
  gl.bindBuffer(gl.ARRAY_BUFFER, gl.createBuffer());
  for (const [name, size, offset] of [['a', 2, 0], ['u', 2, 8], ['c', 4, 16]]) {
    const loc = gl.getAttribLocation(prog, name); gl.enableVertexAttribArray(loc); gl.vertexAttribPointer(loc, size, gl.FLOAT, false, 32, offset); }
  gl.enable(gl.BLEND); gl.blendFunc(gl.SRC_ALPHA, additive ? gl.ONE : gl.ONE_MINUS_SRC_ALPHA);
  gl.viewport(0, 0, 1024, 768); gl.clearColor(0, 0, 0, 0); gl.clear(gl.COLOR_BUFFER_BIT);
  const names = Object.keys(TEX); let pending = names.length; const textures = {};
  for (const name of names) {
    const img = new Image(); img.onload = () => {
      const t = gl.createTexture(); gl.bindTexture(gl.TEXTURE_2D, t);
      gl.texImage2D(gl.TEXTURE_2D, 0, gl.RGBA, gl.RGBA, gl.UNSIGNED_BYTE, img);
      for (const [k, v] of [[gl.TEXTURE_MIN_FILTER, gl.LINEAR], [gl.TEXTURE_MAG_FILTER, gl.LINEAR], [gl.TEXTURE_WRAP_S, gl.CLAMP_TO_EDGE], [gl.TEXTURE_WRAP_T, gl.CLAMP_TO_EDGE]]) gl.texParameteri(gl.TEXTURE_2D, k, v);
      textures[name] = t;
      if (--pending === 0) for (const group of Q) {  // un gruppo per emettitore, nell'ordine del gioco
        if (!!group.add !== additive) continue;
        const data = [];
        for (const [x, y, h, r, g, b, al] of group.quads)
          for (const [dx, dy, u, v] of [[-h, -h, 0, 0], [h, -h, 1, 0], [-h, h, 0, 1], [h, -h, 1, 0], [-h, h, 0, 1], [h, h, 1, 1]])
            data.push(x + dx, y + dy, u, v, r, g, b, al);
        if (!data.length) continue;
        gl.bindTexture(gl.TEXTURE_2D, textures[group.tex]);
        gl.bufferData(gl.ARRAY_BUFFER, new Float32Array(data), gl.DYNAMIC_DRAW); gl.drawArrays(gl.TRIANGLES, 0, data.length / 8);
      }
    };
    img.src = TEX[name];
  }
}
draw(document.getElementById('pn'), false); draw(document.getElementById('pa'), true);
"""


def particles(server, html):
    """[Letto] Particelle vive: sistema `0x00318e50` (+4 elenco di nodi, nodo +8 emettitore, +0xc successivo). Emettitore:
    +0 texture, +4 prima particella, +0x1c attivo, +0x38 dimensione e +0x3c r,g,b,a di riserva, +0x50 posizione,
    +0x94 nome della texture, +0xa1/+0xa2 colore e dimensione presi dalla particella, +0xc4 fermo, +0xc5 fusione
    (0 normale, altrimenti additiva), +0xc6 passi di scia. Particella (elenco concatenato a +0x54): +4 posizione,
    +0x2c velocità, +0x40 dimensione, +0x44 r,g,b,a. Mondo: 100 punti per unità, y verso l'alto. Il colore del vertice
    (0..1) moltiplica la texture senza raddoppio ([Verificato] sulla cattura delle saette; le particelle restano un
    poco più vive che in gioco, [Da chiarire]). Si disegna su due tele (normale e additiva)."""
    quads, textures = [], {}
    node = server.word(PARTICLES + 4)
    while node:
        emitter = server.word(node + 8)
        node = server.word(node + 0xC)
        head = server.word(emitter + 4)
        if not head or not server.read(emitter + 0x1C, 1)[0] or server.read(emitter + 0xC4, 1)[0]:
            continue
        name = wide_string(server, server.word(emitter + 0x94))
        if not name:
            continue
        size0, *colour0 = struct.unpack("<5f", server.read(emitter + 0x38, 20))
        own_colour, own_size = server.read(emitter + 0xA1, 2)
        steps = struct.unpack("<h", server.read(emitter + 0xC6, 2))[0]
        group = []
        while head and len(group) < 600:
            raw = server.read(head, 0x58)
            x, y = struct.unpack_from("<2f", raw, 4)
            velocity = struct.unpack_from("<3f", raw, 0x2C)
            size = struct.unpack_from("<f", raw, 0x40)[0] if own_size else size0
            colour = struct.unpack_from("<4f", raw, 0x44) if own_colour else colour0
            for step in range(max(steps, 1)):  # 0x001e6dc8: con più passi, copie in scia più piccole
                back = step * 0.04 if steps > 1 else 0
                half = (size - (step * 0.05 if steps > 1 else 0)) * 0.5
                group.append([round((x - back * velocity[0]) * 100, 2), round(768 - (y - back * velocity[1]) * 100, 2),
                              round(half * 100, 2), *[round(c, 3) for c in colour]])
            head = struct.unpack_from("<I", raw, 0x54)[0]
        if group:
            quads.append({"tex": name, "add": server.read(emitter + 0xC5, 1)[0] != 0, "quads": group})
            textures[name] = "data:image/png;base64," + base64.b64encode(
                Path(f"analysis/png/Assets/Particles/{name}.png").read_bytes()).decode()
    if not quads:
        return
    for ident, mode in (("pn", ""), ("pa", "mix-blend-mode:plus-lighter;")):
        html.append(f"<canvas id='{ident}' width='1024' height='768' style='position:absolute;left:0;top:0;{mode}"
                    "pointer-events:none'></canvas>")
    html.append("<script>" + PARTICLE_SCRIPT.replace("__QUADS__", json.dumps(quads)).replace(
        "__TEX__", json.dumps(textures)) + "</script>")
    print("particelle:", sum(len(g["quads"]) for g in quads), "quadrati in", len(quads), "emettitori")


def record_address(server, side):
    return table(server, GP - 0x7888) + side * 0xA8


def current_side(server):
    """Il turno: +0 ordine dei giocatori, +0x24 posizione (singleton di 0x00183e18)."""
    turns = server.word(gp_global(server, 0x183E18))
    return server.word(turns + 4 * server.word(turns + 0x24))


def pillarbox(inner):
    """Anteprima per il 16:9 pieno (1366x768, margini di 171). Sul disco `Skin_SidePanel` è solo un abbozzo (immagine
    di 128 punti logici: due pilastri da 48), mentre `SidePanels.xml` descrive fasce da 176: qui il pilastro di
    sinistra viene ripetuto, scelta mia e non del gioco."""
    margin, tiles = 171, []
    for side in (0, 1):
        for i in range(4):
            left = margin - 48 * (i + 1) if side == 0 else 1024 + margin + 48 * i
            tiles.append(f"<div style='position:absolute;left:{left}px;width:48px;height:768px;"
                         f"background:url({image('Skin_SidePanel.png')}) 0 0/128px 1024px;"
                         f"{'transform:scaleX(-1);' if side else ''}'></div>")
    return ([inner[0], "<body style='margin:0;background:#000'>",
             "<div style='position:relative;width:1366px;height:768px;background:#000;overflow:hidden'>"] + tiles +
            [f"<div style='position:absolute;left:{margin}px;top:0;width:1024px;height:768px;overflow:hidden'>"]
            + inner[2:] + ["</div>"])


GRAVITY_VTABLE = 0x2CA0E8  # cGemMovementGravity
XY_VTABLES = (0x2CA0B0, 0x2CA078, 0x2CA040)  # cGemMovementSwap, cGemMovementIllegal, cGemMovementManaDrain


def gem_offsets(server):
    """[Letto] 0x001ad920, 0x001a8148: le gemme in movimento hanno un oggetto nel gestore `*(gp-0x7258)` (vettore di
    puntatori; `+0` colonna, `+4` riga, `+0xc` vtable) che sposta il disegno dalla cella di arrivo: la caduta solo in
    verticale (float `+0x10`), scambio, mossa illecita e prosciugamana in x e y (`+0x10`, `+0x14`).
    La caduta è [Verificata] a occhio (inizio battaglia); gli altri movimenti no."""
    manager = server.word(gp_global(server, 0x1A7C08))
    offsets = {}
    if not manager:
        return offsets
    for entry in vector(server, manager, 4):
        address = struct.unpack("<I", entry)[0]
        if not address:
            continue
        data = server.read(address, 0x18)
        column, row, _, vtable = struct.unpack_from("<2i2I", data, 0)
        x, y = struct.unpack_from("<2f", data, 0x10)
        if vtable == GRAVITY_VTABLE:
            offsets[column, row] = (0, int(x))
        elif vtable in XY_VTABLES:
            offsets[column, row] = (int(x), int(y))
    return offsets


def timers(server, html):
    """Conto alla rovescia delle partite a tempo: i widget str_ltime/icon_ltimebg (e quelli di destra) di
    GameMenu.xml, presi dall'albero delle finestre e disegnati come gli altri menu."""
    import menu_screen  # importa questo modulo: va caricato qui per evitare il ciclo

    wanted = {"icon_ltimebg", "icon_rtimebg", "str_ltime", "str_rtime"}

    def walk(address, ox, oy):
        if not server.read(address, 1)[0]:
            return
        name = server.word(address + 0x28)
        if name and wide_string(server, name) in wanted:
            menu_screen.window(server, html, [], address, ox, oy, [])
            return
        x, y = struct.unpack("<2h", server.read(address + 8, 4))
        child = server.word(address + 0x1C)
        while child:
            walk(child, ox + x, oy + y)
            child = server.word(child + 0x10)

    walk(server.word(menu_screen.ROOT_WINDOW), 0, 0)


def board(server, html, cells):
    """Le gemme della griglia (e i loro numeri sul terminale)."""
    offsets = gem_offsets(server)
    for row in range(9):  # la riga 0 è fuori dalla griglia: si vede solo mentre le gemme entrano
        letters = []
        for column in range(8):
            gem = cells[column * 72 + row * 8]
            letters.append(str(gem))
            rect = source_rect(gem)
            if rect is None or (row == 0 and (column, row) not in offsets):
                continue
            x, y, size, drawn, inset = rect
            dx, dy = offsets.get((column, row), (0, 0))
            html.append(f"<div style='position:absolute;left:{GRID_X + column * CELL + (inset + dx) * SCALE}px;"
                        f"top:{GRID_Y + (row - 1) * CELL + (inset + dy) * SCALE}px;width:{size}px;height:{size}px;"
                        f"background:url(../png/Assets/Skin/Skin_Gems_Grid.png.png) -{x}px -{y}px;"
                        f"transform-origin:0 0;transform:scale({drawn * SCALE / size})'></div>")
        print(" ".join(f"{g:>2}" for g in letters))


def main():
    if "--wide" in sys.argv:
        use_wide()
    server = DebugServer()
    grid = server.word(gp_global(server, 0x1A87D0))  # il singleton della griglia
    cells = server.read(grid, 8 * 9 * 8)  # 8 colonne di 9 righe da 8 byte; la riga 0 è fuori schermo
    html = ["<!DOCTYPE html><meta charset='utf-8'><title>Battaglia</title>",
            f"<body style='margin:0;background:#000'><div style='position:relative;width:{1228 if WIDE else 1024}px;"
            "height:768px;overflow:hidden'>", colour_filters()]
    if WIDE:  # fondo largo al centro (1024) e due fasce laterali da 103 (Skin_SidePanel_Battle); [Ipotesi] le posizioni
        html.append("<img src='../png/Assets/Skin/ps2/Skin_WideBackdrop_Battle.png.png' "
                    "style='position:absolute;left:102px;width:1024px'>")
        for left, source in ((0, 0), (1125, 153)):
            html.append(f"<div style='position:absolute;left:{left}px;width:103px;height:768px;"
                        f"background:url({image('Skin_SidePanel_Battle.png')}) -{source}px 0/256px 1024px'></div>")  # 128x512 salvata, 256x1024 logica
    else:
        html.append("<img src='../png/Assets/Skin/ps2/Skin_Backdrop_Battle.png.png' "
                    "style='position:absolute;width:1024px'>")
    board(server, html, cells)
    for side in range(2):
        panel(server, html, side, server.read(record_address(server, side), 0xA8))
    cursor(server, html, cells)
    live_effects(server, html)
    surroundings(server, html)
    lightning(server, html)
    if not WIDE:
        timers(server, html)
    if not WIDE:
        particles(server, html)
    messages(server, html)
    turn_marker(server, html)
    import menu_screen  # aiuto della battaglia (`img_help_gm`), disegnato sopra tutto
    menu_screen.game_help(server, html)
    out = Path("analysis/ui/battle_wide.html" if WIDE else "analysis/ui/battle.html")
    if "--pillarbox" in sys.argv:  # anteprima 1366x768: [Pianificato] battaglia 4:3 al centro, bordi con i pilastri
        out = Path("analysis/ui/battle_1366.html")
        html = pillarbox(html)
    out.parent.mkdir(parents=True, exist_ok=True)
    out.write_text("\n".join(html) + "</div>", encoding="utf-8")
    print("scritto", out.resolve())


if __name__ == "__main__":
    main()
