"""Composes the battle screen in analysis/ui/battle.html with board and panels read from PCSX2.

It serves to compare the reconstruction with the game by eye (docs/analysis/ui.md). Requires the converted images in
analysis/png (tools/ps2_texture.py) and a battle in progress in the emulator. To be run from the project root.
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
# 4:3 layout: Screens/ps2/GameMenu.xml (icon_grid, icon_gamechar1); cell step from 0x001ad920.
GRID_X, GRID_Y = 312, 196
CELL = 50
RIGHT_PANEL_X = 724
SCALE = 1.0  # [Hypothesis] in 16:9 the board is enlarged by 73/50: cells of 73 (GameMenu_Wide.xml, pad_grid 584)
WIDE = False


def use_wide():
    """Wide layout: Screens/ps2/GameMenu_Wide.xml, 1228x768 canvas (in the menu's local coordinates)."""
    global GRID_X, GRID_Y, CELL, RIGHT_PANEL_X, SCALE, WIDE
    GRID_X, GRID_Y, CELL, RIGHT_PANEL_X, SCALE, WIDE = 317, 86, 73, 928, 73 / 50, True


def gp_global(server, accessor):
    """The address of the singleton: the first `lw rt, offset($gp)` of the accessor."""
    code = server.read(accessor, 0x20)
    for i in range(0, len(code), 4):
        word = int.from_bytes(code[i:i + 4], "little")
        if word >> 26 == 0x23 and (word >> 21) & 31 == 28:
            offset = word & 0xFFFF
            return GP + offset - (0x10000 if offset & 0x8000 else 0)
    raise RuntimeError(f"singleton non trovato in {accessor:#x}")


def source_rect(gem):
    """[Read] 0x001a8960..0x001a8aa8: crop in Skin_Gems_Grid, drawn side and inset."""
    if 1 <= gem <= 7:
        return (gem - 1) * 72, 0, 71, 48, 1
    if 8 <= gem <= 14:
        return (gem - 8) * 72, 72, 71, 48, 1
    if gem == 15:  # red skull, first frame
        return 0, 288, 100, 68, -9
    if gem in (16, 17):
        return (gem - 16) * 72 + 72, 216, 71, 48, 1
    return None


def short(value):
    return value - 0x10000 if value & 0x8000 else value


def wide_string(server, address):
    """16-bit string of the game."""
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
    """First field of the vector held by a singleton (`lw v0, offset($gp)` of the accessor)."""
    return server.word(server.word(singleton))


def words(server, address, count):
    return list(struct.unpack(f"<{count}i", server.read(address, count * 4)))


def vector(server, address, stride):
    begin, end = words(server, address, 2)
    return [server.read(begin + i * stride, stride) for i in range((end - begin) // stride)]


def image(name):
    """The images in the ps2 folders replace those with the same name ([Hypothesis])."""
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
    """The elements with that name, at any depth, as attribute dictionaries."""
    if node["name"] == name:
        yield dict(node["attributes"])
    for child in node["children"]:
        if isinstance(child, dict):
            yield from elements(child, name)


@functools.cache
def fonts():
    """The language's fonts: name -> file, colour and vertical offset (Italian/ps2/Font.xml). Those already in
    StartupFont.xml stay as they were ([Verified] in memory: `font_button`, without offset)."""
    return {entry["tag"]: entry for source in ("ps2/Font", "StartupFont")
            for entry in elements(load(f"analysis/pak/Italian/{source}.xml")[0], "Font")}


@functools.cache
def glyphs(file):
    """Description and image of a font; the version in `ps2/` replaces the one with the same name."""
    for folder in ("Assets/Fonts/ps2", "Assets/Fonts"):
        source = Path(f"analysis/pak/{folder}/{file}.xml")
        if source.exists() and source.stat().st_size:
            table_ = {int(g["code"]): {k: int(v) for k, v in g.items()}
                      for g in elements(load(source)[0], "Glyph")}
            return table_, f"../png/{folder}/{file}.png.png"
    raise FileNotFoundError(file)


@functools.cache
def png_size(path):
    """Width and height of a PNG (IHDR header)."""
    return struct.unpack(">II", Path(path).read_bytes()[16:24])


def sheet_scale(table_, picture):
    """Logical size of a font's image: if the glyphs go out of the image ([Verified] `WC_Message`: glyphs up to
    x 1015, image 512x128) it is stored at half resolution and must be shown enlarged by the same scale."""
    width, height = png_size("analysis/" + picture.removeprefix("../"))
    scale = 1
    while max(g["x"] + g["width"] for g in table_.values()) > width * scale:
        scale *= 2
    return width * scale, height * scale


def measure(value, font):
    """[Read] 0x0022cb10: width of a line, with the first and last character counted apart."""
    table_, _ = glyphs(fonts()[font]["file"].split(chr(92))[-1])
    chosen = [table_.get(32 if c == chr(0xA0) else ord(c), table_[ord("?")]) for c in str(value)]
    return sum(g["leading"] + g["trailing"] if i == 0 else
               g["width"] - g["leading"] if i == len(chosen) - 1 else g["trailing"] for i, g in enumerate(chosen))


def text(html, value, x, y, align="left", font="font_small", alpha=1.0):
    """[Read] 0x0022ce78 (drawing) and 0x0022cb10 (width): the letters are not scaled. The first character does not
    move back by `leading`, but advances by `leading + trailing`; the others move back by `leading` and advance by
    `trailing`; the last counts `width - leading`."""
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
    """One filter per colour: the font's colour multiplies the image."""
    colours = {"".join(f"{int(f[k]):02x}" for k in "rgb"): tuple(int(f[k]) / 255 for k in "rgb")
               for f in fonts().values()}
    return "<svg width='0' height='0' style='position:absolute'>" + "".join(
        f"<filter id='c{name}' color-interpolation-filters='sRGB'><feColorMatrix type='matrix' "
        f"values='{r:.3f} 0 0 0 0 0 {g:.3f} 0 0 0 0 0 {b:.3f} 0 0 0 0 0 1 0'/></filter>"
        for name, (r, g, b) in colours.items()) + "</svg>"


def italian(tag, name="GameText"):
    """The Italian text of a key, from an extracted file."""
    source = to_text(load(f"analysis/pak/Italian/{name}.xml")[0])
    match = re.search(rf'<Text tag="{re.escape(tag)}">([^<]*)</Text>', source)
    return match.group(1) if match else tag


def panel(server, html, side, record):
    """[Read] 0x001a2a28. `record` is the fighter (0xa8 bytes), the character is its first field."""
    x, y = (50, RIGHT_PANEL_X)[side], 50  # icon_gamechar0/1
    if WIDE:
        return wide_panel(server, html, side, record, x, y)
    fields = struct.unpack("<42I", record)
    character, human = fields[0], record[0x10] != 0
    values = words(server, character, 0x1AE // 4 + 1)
    life, mana, xp, gold = values[0x14 // 4], values[0x18 // 4:0x28 // 4], values[0x10 // 4], values[0x28 // 4]
    max_life, level, max_mana = values[0x50 // 4], values[0x54 // 4], values[0x70 // 4:0x80 // 4]

    # name, class and level towards the centre of the screen
    tx, align = (x + 255, "left") if side == 0 else (x - 8, "right")
    text(html, wide_string(server, values[1]), tx, y - 3, align, "font_system")
    if human:  # class name: table of the professions, index at +0x1ac
        index = short(values[0x1AC // 4] & 0xFFFF)
        entry = table(server, GP - 0x7740) + index * 0x174
        text(html, italian(wide_string(server, server.word(entry)), "StandardProfessionsText"), tx, y + 30, align)
    text(html, f"Livello: {level}", tx, y + (55 if human else 35), align)

    portrait = wide_string(server, values[2]).split(chr(92))[-1]  # file path, in the character at +0x08
    if portrait:
        sprite(html, portrait, 0, 0, 256, 256, x + 6, y + 21, 120, 120, mirror=side == 1)

    # status effects: four per row, the rows go up; the icon pulses from 17 to 31 pixels, 2 every 50 ms ([Hypothesis]
    # the time unit), widening around the centre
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

    # four mana columns: capacity and content, scaled on the highest capacity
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

    # spells
    own = set()  # own spells: list at +0xd0 (12 bytes: code, data, and 0 in the third field)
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
        if human and server.read(spell, 4) not in own:  # [Read] 0x001a0948: half as much again
            costs = tuple(cost + cost // 2 for cost in costs)
        row_x, row_y = x + 12, y + 322 + 50 * i
        left = server.word(waiting + 4 * i) if waiting else 0
        # the comparison follows the order of 0x001a3bfc: +0x60, +0x64, +0x68, +0x6c
        ready = turn_side == side and human and record[0x11] and record[0x14] and left <= 0 and all(
            have >= cost for have, cost in zip(pool, costs))
        sprite(html, "Skin_Dialogs_Character.png", 95, 302 if ready else 378, 178, 37, row_x, row_y, 228, 42,
               alpha=0.25 if left > 0 else 1.0)
        if left > 0:  # recharge bar, which in the right panel grows from the right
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
    """[Hypothesis] Panel in the wide layout: the PS2 code does not provide for it, the positions are deduced from
the
    boxes already drawn in `Skin_WideBackdrop_Battle` (the same for both sides, in coordinates relative to x, y)."""
    fields = struct.unpack("<42I", record)
    character, human = fields[0], record[0x10] != 0
    values = words(server, character, 0x1AE // 4 + 1)
    life, mana, xp, gold = values[0x14 // 4], values[0x18 // 4:0x28 // 4], values[0x10 // 4], values[0x28 // 4]
    max_life, level, max_mana = values[0x50 // 4], values[0x54 // 4], values[0x70 // 4:0x80 // 4]

    # name band (50..297, y 50..75): name on the left, level on the right; the class has no deduced place
    text(html, wide_string(server, values[1]), x + 8, y - 3, "left", "font_system")
    text(html, f"Livello: {level}", x + 242, y - 3, "right")

    portrait = wide_string(server, values[2]).split(chr(92))[-1]
    if portrait:  # flame box: 156x156 at (92, 52)
        sprite(html, portrait, 0, 0, 256, 256, x + 92, y + 52, 156, 156, mirror=side == 1)

    html.append("<style>@keyframes pulse{from{transform:translate(-1px,-1px) scale(1.133)}"
                "to{transform:translate(-8px,-8px) scale(2.067)}}</style>")
    effects = table(server, GP - 0x75A0)
    for i, entry in enumerate(vector(server, record_address(server, side) + 0x58, 8)[:16]):  # above the portrait
        icon = server.word(effects + struct.unpack("<I", entry[:4])[0] * 0x24 + 0x14)
        html.append(f"<div style='position:absolute;left:{x + 96 + i % 4 * 26}px;top:{y + 191 - i // 4 * 26}px;"
                    f"width:15px;height:15px;background:url({image('StatusEffects.png')}) -{icon % 16 * 16}px "
                    f"-{icon // 16 * 16}px;transform-origin:0 0;"
                    f"animation:pulse 350ms steps(7) infinite alternate'></div>")

    # life: bar at (2, 27), 244x18, and text in the `icon_enemylifepts` box (x, 75, 250x23)
    sprite(html, "Skin_Battle_Misc.png", 0, 59, life * 172 // max_life, 15, x + 2, y + 27, life * 244 // max_life, 18)
    text(html, f"{life} di {max_life}", x + 125, y + 21, "center")

    # gold and points: the icons are already in the background (centre at x 42, y 67 and 93); the numbers go below
    text(html, gold, x + 42, y + 74, "center", font="font_gold")
    text(html, xp, x + 42, y + 100, "center", font="font_xp")

    items = table(server, GP - 0x77F8)
    for slot, index in enumerate(values[0x88 // 4:0x98 // 4]):  # four boxes of 37 at (2|45, 127|170)
        if index >= 0:
            icon = short(server.word(items + index * 0x28 + 0xC) & 0xFFFF)
            sprite(html, "Items.png", icon % 10 * 50, icon // 10 * 50, 50, 50,
                   x + 2 + slot % 2 * 43, y + 127 + slot // 2 * 43, 37, 37)

    # mana bars: dots already in the background at x 90, y 227 + 25 * i; dark bar (capacity) and light bar (content)
    top = max(max_mana)
    for i in range(4):
        for source, amount in ((462, max_mana[i]), (477, mana[i])):
            width = amount * 110 // top
            if width:
                sprite(html, "Skin_Battle_Misc.png", 203 + 59 * i, source, 57 * width // 110, 14,
                       x + 110, y + 220 + 25 * i, width, 14)
        text(html, mana[i], x + 235, y + 217 + 25 * i, "center")

    # resistances: 2x2 grid in the empty area on the left
    for i, resistance in enumerate(struct.unpack("<4i", record[0x84:0x94])):
        if resistance >= 0:
            bx, by = x + 4 + i % 2 * 38, y + 218 + i // 2 * 50
            sprite(html, "Skin_Dialogs_Character.png", 276 + 35 * i, 193, 34, 36, bx, by, 34, 34)
            text(html, f"{min(resistance, 100)}%", bx + 17, by + 8, "center")
    spells(server, html, side, record, x, y, human, character, values)


def spells(server, html, side, record, x, y, human, character, values):
    """List of the spells (same positions as in 4:3: rows of 50 starting from y + 322)."""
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


# title of the fight by type ([Read] 0x00110918); quests and the other types use a name of their own, not handled
BATTLE_TITLES = {2: "[ENCOUNTER]", 4: "[MPBATTLE]", 6: "[SIEGE]", 7: "[TRAINMOUNTS]", 8: "[CAPTURERUNE]",
                 9: "[TUTORIAL]"}


def animation(html, number, name, frames, size, drawn, x, y, millis):
    """An animation of `UserGraphic`: `frames` are the top left corners of the frames."""
    steps = " ".join(f"{100 * i / len(frames):.2f}%{{background-position:-{fx}px -{fy}px}}"
                     for i, (fx, fy) in enumerate(frames))
    html.append(f"<style>@keyframes a{number}{{{steps}}}</style>"
                f"<div style='position:absolute;left:{x}px;top:{y}px;width:{size}px;height:{size}px;"
                f"background-image:url({image(name)});transform-origin:0 0;transform:scale({drawn / size});"
                f"animation:a{number} {len(frames) * millis}ms step-end infinite'></div>")


def turn_marker(server, html):
    """Turn marker ([Read] 0x00114000). It goes over particles and messages: the game draws the widgets of
    `Screens/ps2/GameMenu.xml` from the last to the first ([Hypothesis], confirmed by the screenshot of the start of a
    battle)."""
    side = current_side(server)
    left = (393, 506)[side]
    glow = [(216 + 65 * i, 216) for i in (0, 1, 2, 3, 2, 1)]  # anim_shieldglow
    if not WIDE:  # [Unclear] where the code puts it in the wide layout
        animation(html, 0, "Skin_Gems_Grid.png", glow, 64, 128, left, 72, 150)
        shield = [(173 + 33 * i, 33 * side) for i in range(9)]  # anim_shieldgreen or anim_shieldred
        animation(html, 1, "Skin_Battle_Misc.png", shield, 32, 32, left + 48, 120, 90)


def surroundings(server, html):
    """Turns to skip, title, turn number (or start text) and L1/R1 buttons."""
    turns = server.word(gp_global(server, 0x183E18))
    for player, x in enumerate((110, 996) if WIDE else (56, 728)):
        missed = server.word(turns + 0x10 + 4 * player)
        if 0 < missed <= 5:
            sprite(html, "Skin_Battle_Misc.png", 0, 74 + 25 * (missed - 1), 90, 24, x, 45 if WIDE else 71, 90, 24)

    kind = server.word(server.word(gp_global(server, 0x165AB8)))
    if kind in BATTLE_TITLES:
        text(html, italian(BATTLE_TITLES[kind]), 614 if WIDE else 512, 38 if WIDE else 618, "center", "font_button")
    # [Read] 0x0011128c..0x001113dc: at turn 0 `[STARTINGGAME]`; with `+0x84` of the menu (choice of a spell's target,
    # [Hypothesis]) the hint to cancel; otherwise `[TURNN]`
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
    for x, source in buttons:  # in 16:9 the icons are 62x28
        sprite(html, "Skin_Gamepad.png", source, 56, 37, 29, x, 710 if WIDE else 686, 62 if WIDE else 37, 28 if WIDE else 29)


def selection(server):
    """State, chosen gem (0 or 1) and direction ([Read] 0x0010f8c0 and 0x0010f930). Only the battle case is handled,
    with byte +0xa of the block at 0x002f9098."""
    base = 0x2F9098
    if not server.read(base + 0xA, 1)[0]:
        return 0, 0, -1
    chosen = server.read(base + 0x121, 1)[0]
    return server.word(base + 0x10C), chosen, words(server, base + 0x134, 1)[0] if chosen else -1


def tint_filter():
    """[Read] 0x001add88: red, green and blue multiplying the ring, moved every frame (50 per second,
    [Hypothesis]) and reversed outside 50..240. Initial values and steps are those of the program (0x002f60d8)."""
    values, steps, frames = [145, 60, 230], [-2, 5, -5], []
    for _ in range(380):  # the common cycle of the three channels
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
    """[Read] 0x001ad920: ring on the marked cell (byte +4), spinning at 1.05 radians per second."""
    marked = [(c, r) for c in range(8) for r in range(9) if cells[c * 72 + r * 8 + 4]]
    if not marked:
        return
    column, row = marked[-1]  # the game draws the last one in scan order
    x, y = GRID_X + column * CELL + SCALE, GRID_Y + (row - 1) * CELL + SCALE
    state, chosen, direction = selection(server)
    picking = state in (1, 6)  # chosen gem: spins twice as fast and goes from green to blue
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
    if chosen and 0 <= direction <= 3:  # arrow towards the gem to swap: up, left, down, right
        dx, dy = ((20, -32), (-32, 20), (20, 72), (72, 20))[direction]
        html.append(f"<div style='position:absolute;left:{x + dx}px;top:{y + dy}px;width:32px;height:32px;"
                    f"background:url({image('Skin_Battle_Misc.png')}) -480px 0;transform:rotate({-90 * direction}deg)'>"
                    f"</div>")


def live_effects(server, html):
    """[Read + Verified in game] Live effects (`Assets/Effects`): system `0x002f6148` (`0x001b1500`), instances of
0x24 bytes at
    `+0x10..+0x14` ([Verified] 5 entries with definitions `SwapGemAI`, `SwapGem`, `MoveGemAI_1`): `+0` active, `+4`
    definition (UTF-16
    name at `+0`; 48 definitions of 0x158 bytes at `+0`), `+8` birth (ms), `+0xc/+0x10` position, relative to the grid
    (`0x001ad8a8`: x = column*50+25, y = row*50-25). Launched by `0x001b1c78`: `SpellSelectGem0` on choice (0x00112970),
    `SpellSelectGem0` and `SpellSelectGem1` on swap (0x001138a8), `SpellDeselectGem` on cancellation, `MoveGemAI_0/1`
    for
    the enemy's move (0x001aa1d8). The state at `now - birth` is shown. [Unclear] whether all effects use the
    grid as origin."""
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


BOLT_GROUPS = (2, 1, 1, 0, 0)  # [Read] 0x002c03b8: strip type of each of the 5 polylines of a bolt
BOLT_STRIPS = {0: lambda v: (438 + 11 * v, 312, 10), 1: lambda v: (350 + 21 * v, 312, 20),
               2: lambda v: (350 + 33 * v, 231, 32)}  # [Read] 0x00115800: x, y, width (height 80) in Skin_Buttons_Misc (`bmp_skin_buttmisc`)


def toward_zero(value, divisor):
    """C integer division (towards zero)."""
    return int(value / divisor)


def bolt_segment(html, kind, a, b, colour, variant):
    """[Read + Verified in game] 0x00115800: vertical strip `kind` (variant 0..3) 1.4 times as long as the segment,
    with the angle pi/2 - atan2(ay - by, ax - bx) (counterclockwise rotation, as in the engine) around the centre, at
    `a + 0.3 (b - a)` (top left corner a + dx/2 - width/2 - dx/5, verified on A = (437, 221),
    B = (372, 205): position (402, 176), length 93, angle 1.329). The ARGB colour of the layer multiplies the strip
    and its opacity, with 255 = neutral ([Verified] measured on the pixels; `bolt<colour>` filter of `lightning`)."""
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
    """[Read] Lightning bolts (`Lightning`, type 6) at `GameMenu+0x44..+0x48`, entries of 0x228 bytes: +4 type,
+8..+0x14 start and
    arrival, +0x20/+0x24 birth and end (500 ms), +0x28 five polylines of 24 points (16-bit x, y, 0x60 bytes each),
    +0x208 number of points, +0x20c five colours. Every 60 ms the game moves the intermediate points again (0x00115440)
    and
    every frame draws each segment with a random variant. The other types (0..5, `Message<Colour>`) are particle
    emitters that follow the path: they are not drawn here."""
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
                 "font_msg_orange", "font_msg_white")  # [Read] 0x00116ea8: colour index -> font


def minigame_messages(server, html, *_):
    """[Read] 0x0010f250 (`img_tmsg`): in battle (flag 0x002f90a2) the list of GameMenu, otherwise that of the spell
game
    (flag 0x002f9eb2, menu 0x002f9ea8, +0x7c, `Messages_Spell`) or of the items, the forge (flag 0x002f93da, menu
    0x002f93d0, +0x58, `Messages_Item`); same entries of 0x34 bytes;
    images `Messages_Item.png` (forge, [Verified] on the text of the band "5 of a kind") and `Messages_Spell.png`
    ([Hypothesis] for the spell study), not `Messages.png`; bands as in battle (types 1, 2, 3, 6) and 0xb (items) / 0xc
    (spells) = (0, 300, 512, 100)."""
    if server.read(0x2F90A2, 1)[0]:
        messages(server, html)
    elif server.read(0x2F9EB2, 1)[0]:
        messages(server, html, 0x2F9EA8 + 0x7C, {**BANNERS, 0xB: (0, 300, 512, 100)}, "Messages_Spell")
    elif server.read(0x2F93DA, 1)[0]:
        messages(server, html, 0x2F93D0 + 0x58, {**BANNERS, 0xC: (0, 300, 512, 100)}, "Messages_Item")


def messages(server, html, where=0x2F9098 + 0x54, banners=None, sheet="Messages"):
    """[Read] Text messages ("+4", "Extra turn"...): list of GameMenu (`0x002f9098`) at `+0x54..+0x58`, entries of
0x34
    bytes, filled by 0x00115d10 and moved by 0x00116be8; drawn by 0x00116fc0 (type 0) with 0x002296e8(font, x, y,
    text, transparency). Entry: +0 type, +4 text, +8 colour, +0x1c/+0x20 current position (x = CENTRE of the text, y =
    top; [Verified] on
    "Howl" at x = 512), +0x2c transparency 0..255, rendered as value/255. They last 2.6 s: they go down 80 points ("+N")
    or rise, and from halfway they
    fade. Types 1..10 (bands and circles): `banner` and `resisted` (0x00116498 creates them in the same list)."""
    banners = banners or BANNERS
    for entry in vector(server, where, 0x34):
        kind, string, colour = struct.unpack_from("<iIi", entry, 0)
        x, y, alpha = struct.unpack_from("<2i", entry, 0x1C) + struct.unpack_from("<i", entry, 0x2C)
        opacity = alpha / 255  # [Verified] measured on the pixels ("+N" texts, bands and circles): not twice the GS
        if kind == 0 and 0 <= colour < len(MESSAGE_FONTS):
            text(html, wide_string(server, string), x, y, "center", MESSAGE_FONTS[colour], opacity)
        elif kind in banners:
            banner(html, kind, x, y, opacity, banners, sheet)
        elif kind in RESIST_RINGS:
            resisted(html, kind, x, y, alpha, opacity)


# [Read] 0x00116fc0: type -> crop (x, y, width, height) of `bmp_messages` (English\Messages.png, here
# Italian\Messages.png); the band is drawn as wide as the crop (0x00117488) and centred on the entry's position.
BANNERS = {1: (0, 0, 512, 100), 2: (0, 100, 512, 100), 3: (0, 200, 512, 100), 4: (0, 300, 244, 100),
           5: (244, 300, 268, 100), 6: (0, 400, 512, 100)}
BANNER_TEXTS = {1: "Prosciuga-Mana / Mosse esaurite", 2: "4 di un tipo", 3: "5 di un tipo", 4: "Comincia tu",
                5: "Comincia il nemico", 6: "Sforzo eroico"}  # [Verified] looking at the Italian image
# types 7..10: magic circle of `bmp_resistspell` (Assets\Graphics\ResistMessage.png, 256x256 each) and `[SPELLRESISTED]`
# text with the font of the colour: green, red, yellow, cyan
RESIST_RINGS = {7: (0, 0, "font_msg_green"), 8: (256, 0, "font_msg_red"), 9: (0, 256, "font_msg_yellow"),
                10: (256, 256, "font_msg_cyan")}


def banner(html, kind, x, y, opacity, banners=None, sheet="Messages"):
    """Text band (types 1..6): crop of Messages.png, width and height of the crop, centred on (x, y)."""
    sx, sy, width, height = (banners or BANNERS)[kind]
    html.append(f"<div style='position:absolute;left:{x - width // 2}px;top:{y - height // 2}px;width:{width}px;"
                f"height:{height}px;opacity:{opacity:.3f};background:url(../png/Italian/{sheet}.png.png) -{sx}px -{sy}px'>"
                "</div>")


def resisted(html, kind, x, y, alpha, opacity):
    """[Read] 0x00116fc0 and 0x00117488 (types 7..10): the circle has side `512 - transparency` (it grows while it
fades:
    the fade starts at once, `+0x30` = birth) and rotates by `transparency/255` radians (counterclockwise); below the
    circle,
    centred, `[SPELLRESISTED]` with the same transparency. [Verified] type 8 against a screenshot."""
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


PARTICLES = 0x318E50  # particle system ([Read] 0x0020d660, 0x0020c9a0, 0x001e6dc8)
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
    """[Read] Live particles: system `0x00318e50` (+4 list of nodes, node +8 emitter, +0xc next). Emitter:
    +0 texture, +4 first particle, +0x1c active, +0x38 size and +0x3c fallback r,g,b,a, +0x50 position,
    +0x94 texture name, +0xa1/+0xa2 colour and size taken from the particle, +0xc4 stopped, +0xc5 blending
    (0 normal, otherwise additive), +0xc6 trail steps. Particle (linked list at +0x54): +4 position,
    +0x2c speed, +0x40 size, +0x44 r,g,b,a. World: 100 points per unit, y upwards. The vertex colour
    (0..1) multiplies the texture without doubling ([Verified] on the capture of the bolts; particles stay a
    little brighter than in the game, [Unclear]). Drawn on two canvases (normal and additive)."""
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
            for step in range(max(steps, 1)):  # 0x001e6dc8: with several steps, smaller trailing copies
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
    """The turn: +0 order of the players, +0x24 position (singleton of 0x00183e18)."""
    turns = server.word(gp_global(server, 0x183E18))
    return server.word(turns + 4 * server.word(turns + 0x24))


def pillarbox(inner):
    """Preview for full 16:9 (1366x768, margins of 171). On the disc `Skin_SidePanel` is only a sketch (image
    of 128 logical points: two pillars of 48), while `SidePanels.xml` describes bands of 176: here the left
    pillar is repeated, my choice and not the game's."""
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
    """[Read] 0x001ad920, 0x001a8148: the moving gems have an object in the manager `*(gp-0x7258)` (vector of
    pointers; `+0` column, `+4` row, `+0xc` vtable) that shifts the drawing from the arrival cell: the fall only
    vertically (float `+0x10`), swap, illegal move and mana drain in x and y (`+0x10`, `+0x14`).
    The fall is [Verified] by eye (start of battle); the other movements are not."""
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
    """Countdown of the timed games: the widgets str_ltime/icon_ltimebg (and the right ones) of
    GameMenu.xml, taken from the window tree and drawn like the other menus."""
    import menu_screen  # imports this module: it must be loaded here to avoid the cycle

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
    """The gems of the grid (and their numbers on the terminal)."""
    offsets = gem_offsets(server)
    for row in range(9):  # row 0 is outside the grid: visible only while the gems enter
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
    grid = server.word(gp_global(server, 0x1A87D0))  # the grid singleton
    cells = server.read(grid, 8 * 9 * 8)  # 8 columns of 9 rows of 8 bytes; row 0 is off screen
    html = ["<!DOCTYPE html><meta charset='utf-8'><title>Battaglia</title>",
            f"<body style='margin:0;background:#000'><div style='position:relative;width:{1228 if WIDE else 1024}px;"
            "height:768px;overflow:hidden'>", colour_filters()]
    if WIDE:  # wide background in the centre (1024) and two side bands of 103 (Skin_SidePanel_Battle); [Hypothesis] the positions
        html.append("<img src='../png/Assets/Skin/ps2/Skin_WideBackdrop_Battle.png.png' "
                    "style='position:absolute;left:102px;width:1024px'>")
        for left, source in ((0, 0), (1125, 153)):
            html.append(f"<div style='position:absolute;left:{left}px;width:103px;height:768px;"
                        f"background:url({image('Skin_SidePanel_Battle.png')}) -{source}px 0/256px 1024px'></div>")  # 128x512 saved, 256x1024 logical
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
    import menu_screen  # battle help (`img_help_gm`), drawn over everything
    menu_screen.game_help(server, html)
    out = Path("analysis/ui/battle_wide.html" if WIDE else "analysis/ui/battle.html")
    if "--pillarbox" in sys.argv:  # 1366x768 preview: [Planned] 4:3 battle in the centre, edges with the pillars
        out = Path("analysis/ui/battle_1366.html")
        html = pillarbox(html)
    out.parent.mkdir(parents=True, exist_ok=True)
    out.write_text("\n".join(html) + "</div>", encoding="utf-8")
    print("scritto", out.resolve())


if __name__ == "__main__":
    main()
