#!/usr/bin/env python3
"""Redraws in HTML the open menus, reading the window tree from the game running on PCSX2.

Usage: py -3.11 tools/menu_screen.py            (writes analysis/ui/menu.html)
     py -3.11 tools/menu_screen.py --list     (also lists the named widgets)
     py -3.11 tools/menu_screen.py --watch    (at every hero page opened saves the RAM in analysis/ui/ram/;
                                               stay on each about twenty seconds; Ctrl+C to finish)
     py -3.11 tools/menu_screen.py --ram FILE (redraws from a saved RAM into analysis/ui/FILE.html)

[Read] The common window is at *0x002f7264; children are drawn from +0x1c following the sibling +0x10. Window:
+0 visible (byte), +6 state (16 bit), +8..+0xe x, y, width, height (x and y relative to the parent +0x20, 0x00234d08 and
0x00234cc0), +0x24 text, +0x28 name, +0x60 vtable. Graphics and fonts have their own name at +0, the same as in
`Assets.xml`. The drawings per class are entry 31 of the vtables (original names from the RTTI). Of the graphics drawn
by the program (`UserGraphic`) the fading background, the mist, the hero sheet and its list, the map and the quest box
(map_draw.py) and the particles are reconstructed; the others are listed (those of the battle are drawn by
battle_screen.py).
"""
import functools
import re
import struct
import sys
import time
from pathlib import Path

import battle_screen as battle
import credits
from map_draw import asset_picture, campaign_map, current_hero, piece, quest_box, translate
from pcsx2_watch_gold import DebugServer
from xml_binary import load, to_text

ROOT_WINDOW = 0x2F7264
STATIC_ICON, STATIC_STRING, GAMEPAD_BUTTON = 0x2CC6D0, 0x2CC808, 0x2CB638
BUTTON, TEXT_BUTTON, DOUBLE_TEXT_BUTTON = 0x2CB8C0, 0x2CCA80, 0x2CC940
CHECK_BOX, VERTICAL_SCROLLBAR = 0x2CBA00, 0x2CC440
DROP_LIST, GAMEPAD_DROP_LIST, EDIT_BOX = 0x2CBC78, 0x2CB770, 0x2CBDB0
HERO_DETAILS = 0x2F9318  # list data of `img_herodetails`


@functools.cache
def assets():
    """From Assets/ps2/Assets.xml: bitmap files, crops, animations and graphics of the program."""
    source = to_text(load("analysis/pak/Assets/ps2/Assets.xml")[0])
    bitmaps = dict(re.findall(r'<Bitmap tag="([^"]+)"[^>]*>([^<]+)</Bitmap>', source))
    images = {a["tag"]: a for a in (dict(re.findall(r'(\w+)="([^"]*)"', line))
                                    for line in re.findall(r"<BitmapImage [^>]*>", source))}
    animations = {tag: re.findall(r'<Frame image="([^"]+)"', body) for tag, body in
                  re.findall(r'<Animation tag="([^"]+)"[^>]*>(.*?)</Animation>', source, re.S)}
    user = set(re.findall(r'<UserGraphic tag="([^"]+)"', source))
    return bitmaps, images, animations, user


def picture_file(bitmap):
    """The extracted PNG of a bitmap (the ps2 version, if any) with its size."""
    path = assets()[0][bitmap].replace(chr(92), "/").replace("English/", "Italian/")
    folder, _, name = path.rpartition("/")
    for candidate in (f"{folder}/ps2/{name}", path):
        file = Path(f"analysis/png/{candidate}.png")
        if file.exists():
            return (f"../png/{candidate}.png", *battle.png_size(file))
    raise FileNotFoundError(path)


@functools.cache
def picture(bitmap):
    """The PNG of a bitmap and its logical size (some are saved at half resolution)."""
    images = assets()[1]
    url, width, height = picture_file(bitmap)
    uses = [i for i in images.values() if i["bitmap"] == bitmap]
    wide = max((int(i["x"]) + int(i["width"]) for i in uses), default=width)
    tall = max((int(i["y"]) + int(i["height"]) for i in uses), default=height)
    scale = 2 if wide > width or tall > height else 1
    return url, width * scale, height * scale


def stretched(html, url, source, total, x, y, width, height, opacity=1.0):
    """The crop `source` (x, y, width, height) of an image of size `total`, stretched over (x, y, width, height)."""
    sx, sy, sw, sh = source
    fx, fy = width / sw, height / sh
    html.append(f"<div style='position:absolute;left:{x}px;top:{y}px;width:{width}px;height:{height}px;"
                f"opacity:{opacity:.3f};"
                f"background:url(\"{url}\") -{sx * fx}px -{sy * fy}px/{total[0] * fx}px {total[1] * fy}px'></div>")


def backdrop_fading(server, html, x, y, width, height):
    """[Read] 0x00157ef8: `bmp_skin_backdrop` full screen, with opacity rising from 0 to 255 between the instants
    gp-0x7a24 and gp-0x7a20 (then it stays full). The side bands (outside the 4:3 screen) are not drawn."""
    start, end = server.word(battle.GP - 0x7A28), server.word(battle.GP - 0x7A24)
    done = server.read(battle.GP - 0x7A20, 1)[0]
    now = server.word(0x318E48)
    opacity = 1.0 if done or now >= end or end == start else max(now - start, 0) / (end - start)
    url, total_w, total_h = picture("bmp_skin_backdrop")
    stretched(html, url, (0, 0, 1024, 768), (total_w, total_h), x, y, width, height, opacity)


def mist(server, html, x, y, width, height):
    """[Read] 0x001317b8: two layers of four 1566x968 boxes of `Mist.png` (crop 1, 1, 254, 254), around the
    moving points 0x002f55b8/bc and 0x002f55c0/c4; opacity from 0x002f55a8 to 0x002f55ac between the instants
    0x002f55b0 and 0x002f55b4 (clock 0x002f7dbc)."""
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


def blit(html, bitmap, source, x, y, width, height=None, opacity=1.0):
    """A crop of a named bitmap, stretched over a square (or over the given size)."""
    url, total_w, total_h = picture(bitmap)
    stretched(html, url, source, (total_w, total_h), x, y, width, height or width, opacity)


def hero_header(server, html, x, y, width=None, height=None, player=0):
    """[Read] 0x001a19e0 (`img_small_hero`): name, portrait, class, level, gold, experience and next threshold."""
    hero = current_hero(server, player)
    if not hero:
        return
    word = lambda offset: server.word(hero + offset)
    string = lambda address: battle.wide_string(server, address)
    battle.text(html, string(word(4)), x + 10, y + 9, "left", "font_button")
    blit(html, "bmp_characterbg", (0, 0, 128, 128), x + 20, y + 57, 85)
    portrait = string(word(8)).split(chr(92))[-1]
    if portrait:
        battle.sprite(html, portrait, 0, 0, 256, 256, x + 20, y + 57, 85, 85)
    profession = struct.unpack("<h", server.read(hero + 0x1AC, 2))[0]
    entry = battle.table(server, battle.GP - 0x7740) + profession * 0x174
    name = battle.italian(string(server.word(entry)), "StandardProfessionsText")
    level = word(0x54)
    battle.text(html, name, x + 130, y + 56, "left", "font_system")
    battle.text(html, f"Livello: {level}", x + 130, y + 79, "left", "font_system")
    blit(html, "bmp_skin_dlgchar", (494, 269, 18, 18), x + 130, y + 107, 20)
    blit(html, "bmp_skin_dlgchar", (494, 288, 18, 18), x + 260, y + 107, 20)
    battle.text(html, word(0x80), x + 152, y + 102, "left", "font_system")
    battle.text(html, word(0x58), x + 282, y + 104, "left", "font_system")
    # [Read] cHero::vf21 (0x00189d00): threshold of the next level in the profession, +0x50 + 4 * level (up to 50)
    if level < 50:
        threshold = server.word(entry + 0x50 + 4 * (level + 1))
        battle.text(html, battle.italian("[NEXTLEVEL_N]").replace("%d", str(threshold)), x + 380, y + 124,
                    "right", "font_small_dark")


def hero_sheet(server, html, x, y, width, height, player=0):
    """[Read] 0x001a20d0 (`img_large_hero`): the header, the seven skills and battles and victories. [Hypothesis] the
    values are the base ones (+0x34): the game passes them through a method that may add bonuses (0x001868e0)."""
    hero = current_hero(server, player)
    if not hero:
        return
    hero_header(server, html, x, y, player=player)
    skills = struct.unpack("<7i", server.read(hero + 0x34, 28))
    keys = ("EARTHMASTERY", "FIREMASTERY", "AIRMASTERY", "WATERMASTERY", "BATTLE", "CUNNING", "MORALE")
    rows = (157, 177, 197, 217, 242, 262, 282)
    icons = (161, 181, 201, 221, 246, 266, 286)
    for i, key in enumerate(keys):
        blit(html, "bmp_charicons", (32 * i, 0, 32, 32), x + 15, y + icons[i], 20)
        battle.text(html, battle.italian(f"[{key}]"), x + 36, y + rows[i], "left", "font_system")
        battle.text(html, skills[i], x + 280, y + rows[i], "left", "font_system")
    for key, offset, top in (("BATTLES_N", 0x1AE, 322), ("VICTORIES_N", 0x1B0, 342)):
        value = struct.unpack("<h", server.read(hero + offset, 2))[0]
        battle.text(html, battle.italian(f"[{key}]").replace("%d", str(value)), x + 14, y + top, "left",
                    "font_small_dark")


def hero_details(server, html, x, y, width, height):
    """[Read] 0x0012ba10 (`img_herodetails`), data at 0x002f9318: +0x50 first entry, +0x54 visible entries, +0x58
chosen,
    +0x5c/+0x60/+0x64 columns, +0x68 entries of 0x30 bytes (+0/+4/+8 texts, +0xc -1 = title, +0x10/+0x11 colour,
    +0x14 bitmap and +0x18 crop of the icon, +0x20..+0x2c four graphics). Help box (+0x78 and, with the pad,
    +0xb4): size at +0x80, title and lines from +0x88; with +0x4c equal to 1 (spell page) there is also
    the line of the mana costs (`spell_help`)."""
    first, count, chosen, icon_x = struct.unpack("<4i", server.read(HERO_DETAILS + 0x50, 16))
    name_x, _, second_x = struct.unpack("<3H", server.read(HERO_DETAILS + 0x60, 6))
    items = server.word(HERO_DETAILS + 0x68)
    for row in range(count):
        raw = server.read(items + (first + row) * 0x30, 0x30)
        text1, text2, text3, kind = struct.unpack_from("<3Ii", raw, 0)
        grey, green, bitmap = raw[0x10], raw[0x11], struct.unpack_from("<I", raw, 0x14)[0]
        top = y + row * 26 + 8
        string = lambda address: battle.wide_string(server, address) if address else ""
        if first + row == chosen:  # [Hypothesis] height and opacity of the selection bar
            blit(html, "bmp_skin_battlemisc", (0, 206, 200, 50), x - 12, top - 2, 400, 26, 0.5)
        if bitmap:
            source = struct.unpack_from("<4h", raw, 0x18)
            tag = string(server.word(bitmap))
            if tag in assets()[0]:
                blit(html, tag, source, x + icon_x + 2, top - 3, 24)
        if kind == -1:
            battle.text(html, string(text1), x + 225, top, "center", "font_system_yellow")
            continue
        font = ("font_system_green" if green else "font_system" if grey or kind < 0 else "font_system_red")
        if first + row == chosen and server.word(0x34145C) == 1:
            font = "font_system"  # [Read] with the gamepad the chosen row is always light
        battle.text(html, string(text1), x + name_x, top, "left", font)
        value = string(text2)
        battle.text(html, value, x + second_x, top, "left", font)
        table_, _ = battle.glyphs(battle.fonts()[font]["file"].split(chr(92))[-1])
        pen = x + second_x + sum(table_.get(ord(c), table_[ord("?")])["trailing"] for c in value) + 4
        for address in struct.unpack_from("<4I", raw, 0x20):
            if address:
                graphic(server, html, [], address, pen, top + 1, 24, 24)
                pen += 26
        battle.text(html, string(text3), pen, top, "left", font)
    if help_shown(server, HERO_DETAILS, 0x78, 0xB4):
        if server.word(HERO_DETAILS + 0x4C) != 1:
            help_box(server, html, HERO_DETAILS + 0x80, [HERO_DETAILS + 0x88 + 4 * i for i in range(6)],
                     ("font_system_dark", "font_system"), 20)
        else:
            spell_help(server, html)


def spell_help(server, html):
    """[Read] 0x0012ba10, branch of +0x4c equal to 1 (spells): title, a line of four mana costs (20-pixel icon of
    bmp_skin_dlgchar and digit, in steps of 65 from -120 from the centre) and then the description lines."""
    x, y, width, height = struct.unpack("<4h", server.read(HERO_DETAILS + 0x80, 8))
    help_box(server, html, HERO_DETAILS + 0x80, [HERO_DETAILS + 0x88], ("font_system_dark", "font_system"))
    centre, top = x + width // 2, y + 25
    for index, source_y in enumerate((0xC1, 0xD4, 0xE7, 0xFA)):
        value = server.word(HERO_DETAILS + 0xA4 + 4 * index)
        if value and battle.wide_string(server, value):
            left = centre - 0x78 + 0x41 * index
            blit(html, "bmp_skin_dlgchar", (0x1EE, source_y, 18, 18), left, top + 5, 20)
            battle.text(html, battle.wide_string(server, value), left + 0x18, top, "left", "font_system")
    top += 20
    for offset in (0xA0, 0x8C, 0x90, 0x94, 0x98, 0x9C):
        value = server.word(HERO_DETAILS + offset)
        if value and battle.wide_string(server, value):
            battle.text(html, battle.wide_string(server, value), centre, top, "center", "font_system")
            top += 20


def item_card(server, html, data, layout):
    """A "More info" box of the Shop ([Read] 0x0014f208): head, one band per description line and foot,
    each in three pieces of bmp_skin_dlgmain; then icon, title, name, price and description."""
    x, y, width = struct.unpack("<3h", server.read(data + layout["place"], 6))
    middle = struct.unpack("<h", server.read(data + layout["middle"], 2))[0]
    count = server.word(data + layout["count"])
    (head, row, foot), (left, centre, right) = layout["source_rows"], layout["source_columns"]
    top = y
    for (sy, sh), tall in [(head, layout["head"])] + [(row, layout["step"])] * count + [(foot, layout["step"])]:
        for (sx, sw), dx, dw in ((left, 0, layout["edges"][0]), (centre, layout["edges"][0], middle),
                                 (right, layout["edges"][0] + middle, layout["edges"][1])):
            blit(html, "bmp_skin_dlgmain", (sx, sy, sw, sh), x + dx, top, dw, tall)
        top += tall
    icon = server.word(data + layout["icon"])
    ix, iy, side = layout["icon_at"]
    blit(html, "bmp_items", ((icon % 10) * 50, (icon // 10) * 50, 50, 50), x + ix, y + iy, side)
    text_ = lambda offset: battle.wide_string(server, server.word(data + offset)) if server.word(data + offset) else ""
    title, name, price, lines = layout["texts"]
    fonts_ = layout["fonts"]
    battle.text(html, text_(title), x + width // 2, y + 0x14, "center", fonts_[0])
    for offset, (tx, ty), font in ((name, layout["name_at"], fonts_[1]), (price, layout["price_at"], fonts_[2])):
        battle.text(html, text_(offset), x + tx, y + ty, "left", font)
    for index in range(count):
        tx, ty = layout["lines_at"]
        battle.text(html, text_(lines + 4 * index), x + tx, y + ty + index * 0x18, "left", fonts_[3])


# The pointed item (data +0x68..+0x9c) and, next to it, the one already in use in the same slot (+0xa4..+0xc8).
ITEM_CARD = {"place": 0x70, "middle": 0x9C, "count": 0x78, "icon": 0x6C, "icon_at": (0x21, 0x44, 0x2C),
             "source_rows": ((0, 0x55), (0x55, 0x12), (0x67, 0x11)),
             "source_columns": ((0, 0x50), (0x50, 200), (0x118, 0x24)), "edges": (0x72, 0x33), "head": 140, "step": 30,
             "texts": (0x7C, 0x80, 0x84, 0x88), "name_at": (99, 0x39), "price_at": (0x61, 0x66),
             "lines_at": (0x19, 0x89), "fonts": ("font_small", "font_button_yellow", "font_system_gray", "font_system")}
USED_CARD = {"place": 0xA6, "middle": 0xA0, "count": 0xB4, "icon": 0xB0, "icon_at": (0x23, 0x46, 0x20),
             "source_rows": ((0x79, 0x46), (0xBF, 0xF), (0xCE, 0x11)),
             "source_columns": ((0, 0x3C), (0x3C, 0x80), (0xBC, 0x1C)), "edges": (0x62, 0x2D), "head": 130, "step": 25,
             "texts": (0xBC, 0xC0, 0xC4, 0xC8), "name_at": (0x52, 0x3D), "price_at": (0x52, 0x5F),
             "lines_at": (0x1C, 0x7F),
             "fonts": ("font_small", "font_system_yellow", "font_small_gray", "font_small")}


def shop_list(server, html, x, y, width, height):
    """[Read] 0x0014f208 (`img_shoplist`), data at 0x002f9cf0: +0x48..+0x4c entries of 0x1c bytes, +0x58 first, +0x5c
    visible, +0x60 chosen, +0xdc checks the gold. Entry: +0 type (0 header, 1 item, 2 other), +4 name, +8
    category or item index, +0x10 requirement (0 none, 1 level, 2 skill +0x14), +0x16 value, +0x18
    price. With +0x64 on the "More info" boxes open (with the pad only if +0xe4 too)."""
    hero = current_hero(server)
    data = 0x2F9CF0
    begin, end = struct.unpack("<2I", server.read(data + 0x48, 8))
    first, count, chosen = struct.unpack("<3i", server.read(data + 0x58, 12))
    check_gold = server.read(data + 0xDC, 1)[0]
    items = server.word(server.word(0x2F5AF8))
    string = lambda address: battle.wide_string(server, address) if address else ""
    stats = ("earth", "fire", "air", "water", "battle", "cunning", "morale")
    for index in range(first, min(first + count, (end - begin) // 0x1C)):
        raw = server.read(begin + index * 0x1C, 0x1C)
        kind, name, which = struct.unpack_from("<3i", raw, 0)
        need, (stat, value), price = struct.unpack_from("<i", raw, 0x10)[0], struct.unpack_from("<2h", raw, 0x14), \
            struct.unpack_from("<i", raw, 0x18)[0]
        top = y + (index - first) * 26 + 13
        if index == chosen and server.word(0x34145C) == 1:
            blit(html, "bmp_skin_battlemisc", (0, 206, 200, 50), x - 12, top - 2, 400, 26, 0.5)
        if kind == 0:
            battle.text(html, battle.italian(f"[ITMLOC{which}_HEADING]"), x + 362, top, "center", "font_system_yellow")
            continue
        font = "font_system"
        if check_gold and server.word(hero + 0x80) < price:
            font = "font_system_gray"
        icon = None
        if kind == 1:  # the icon comes from the item table (0x28 bytes, image index at +0xc)
            icon = struct.unpack("<h", server.read(items + which * 0x28 + 0xC, 2))[0]
            if not usable(server, hero, need, stat, value):
                font = "font_system_red"
            blit(html, "bmp_items", ((icon % 10) * 50, (icon // 10) * 50, 50, 50), x + 42, top - 4, 24)
        else:
            if need == 1 and server.word(hero + 0x54) < value:
                font = "font_system_red"
            blit(html, "bmp_items", (50, 400, 50, 50), x + 42, top - 4, 24)
        battle.text(html, string(name), x + 68, top - 6, "left", font)
        if need == 0:
            battle.text(html, battle.italian("[RESTRICTION_NONE]"), x + 350, top - 6, "left", font)
        elif need == 1:
            battle.text(html, battle.italian("[RESTRICTION_LEVEL]").replace("%d", str(value)), x + 350, top - 6,
                        "left", font)
        elif need == 2:
            words_ = battle.italian("[REQUIRES_]")
            battle.text(html, words_, x + 350, top - 6, "left", font)
            after = text_width(words_, font)
            if 0 <= stat <= 6:
                named_graphic(html, f"img_ci_{stats[stat]}", x + 352 + after, top - 5, 24)
            battle.text(html, value, x + 378 + after, top - 6, "left", font)
        battle.text(html, battle.italian("[NGOLD]").replace("%d", str(price)), x + 720, top - 6, "right", font)
    shown = server.read(data + 0x64, 1)[0] and (server.word(0x34145C) != 1 or server.read(data + 0xE4, 1)[0])
    if shown:
        item_card(server, html, data, ITEM_CARD)
        if server.read(data + 0xA4, 1)[0]:
            item_card(server, html, data, USED_CARD)


def usable(server, hero, need, stat, value):
    """[Hypothesis] the game asks 0x0018bed0 whether the hero can use the item: here the entry's requirement is
checked."""
    if need == 1:
        return server.word(hero + 0x54) >= value
    if need == 2 and 0 <= stat <= 6:
        return server.word(hero + 0x34 + 4 * stat) >= value
    return True


def named_graphic(html, tag, x, y, side):
    entry = assets()[1].get(tag)
    if entry:
        blit(html, entry["bitmap"], tuple(int(entry[k]) for k in ("x", "y", "width", "height")), x, y, side)


def text_width(value, font):
    return battle.measure(value, font)


def quest_list(server, html, x, y, width, height):
    """[Read] 0x0011cc08 (`img_getquestlist`), data at 0x002f9228: +0x44 first entry, +0x48 how many, +0x4c chosen,
+0x50
    entries of 0x70 bytes (+4 icon, +0xc/+0xd/+0xe font, +0x10 name). The chosen one is a white box."""
    first, count, chosen, entries = struct.unpack("<4i", server.read(0x2F9228 + 0x44, 16))
    string = lambda address: battle.wide_string(server, address)
    plain, second, third, fourth = (string(a) for a in (0x2D5E88, 0x2D5EA0, 0x2D5EC8, 0x2D5EE8))
    for i in range(count):
        entry = entries + (first + i) * 0x70
        icon = server.word(entry + 4)
        a, b, c = server.read(entry + 0xC, 3)
        font = second if b else fourth if c else third if a else plain
        top = y + i * 21
        if first + i == chosen:
            html.append(f"<div style='position:absolute;left:{x + 4}px;top:{top + 7}px;width:331px;height:21px;"
                        "border:1.6px solid #fff;box-sizing:border-box'></div>")  # one GS pixel, like the roads
        if 0 <= icon <= 2:
            named_graphic(html, string((0x2D5F10, 0x2D5F30, 0x2D5F50)[icon]), x + 12, top + 8, 20)
        battle.text(html, string(entry + 0x10), x + 36, top + 5, "left", font)


def runtime_texture(server, texture):
    """Path and size of a texture loaded by the program ([Read] the pointer goes to an object whose first field
    points to [width, height, ..., path at +8])."""
    record = server.word(texture)
    return battle.wide_string(server, record + 8), struct.unpack("<2H", server.read(record, 4))


def runtime_piece(server, html, texture, source, x, y, width):
    """Crop `source` of a texture chosen by the program, stretched to `width` pixels (same scale in height).
    The extracted file may be at half resolution: the sizes declared in the texture are used."""
    path, total = runtime_texture(server, texture)
    try:
        url, _ = asset_picture(path if path.lower().endswith(".png") else path + ".png")
    except FileNotFoundError:
        return
    stretched(html, url, source, total, x, y, width, round(source[3] * width / source[2]))


def companion_banner(server, html, *_):
    """[Read] 0x00107b80 → 0x001082a8 (`img_companions`, data 0x002f8c68): for every activated companion (count at
+0x64,
    entries of 0x2c bytes at +0x68: record +0, x +4, y +8, alpha +0x10, visible +0x14, finished +0x15, portrait
    texture +0x28), in order: 192×192 panel of `bmp_skin_dlgmain` (0x140,0xc1) at (x, y); four strips (0,0xe0,50,20) 200
    wide at (x-4, y+0xc0), 252 at (x-30, y-30), 232 at (x-20, y-20), 212 at (x-10, y-10); name (record+4, `font_button`)
    at
    (x+0x60, y-0x18); portrait (entry texture) 128 px at (x+0x11, y+0x30); balloon (0,0,480,128) of `bmp_speechbubble`
    at (x+0x80, y+10) with the speech (record+0x14, `font_speech`, box 0x1b8×0x6c from (x+0x94, y+0x14), flag 9);
    description
    (record+8, `font_system`, 200×200 box from (x-4, y+0xc0), flag 0xc). [Verified] against `cmp2` (one companion)."""
    menu = 0x2F8C68
    for index in range(server.word(menu + 0x64)):
        entry = menu + 0x68 + 0x2C * index
        record, x, y = server.word(entry), *struct.unpack("<2I", server.read(entry + 4, 8))
        if not record or server.read(entry + 0x15, 1)[0] or not server.read(entry + 0x14, 1)[0]:
            continue
        text = lambda offset: battle.wide_string(server, server.word(record + offset)) if server.word(record + offset) else ""
        blit(html, "bmp_skin_dlgmain", (0x140, 0xC1, 0xC0, 0xC0), x, y, 0xC0)
        for dx, dy, width in ((-4, 0xC0, 200), (-0x1E, -0x1E, 252), (-0x14, -0x14, 232), (-10, -10, 212)):
            blit(html, "bmp_skin_dlgmain", (0, 0xE0, 0x32, 0x14), x + dx, y + dy, width, 0x14 * width // 0x32)
        battle.text(html, text(4), x + 0x60, y - 0x18, "center", "font_button")
        runtime_piece(server, html, server.word(entry + 0x28), (0, 0, 256, 256), x + 0x11, y + 0x30, 0x80)
        blit(html, "bmp_speechbubble", (0, 0, 0x1E0, 0x80), x + 0x80, y + 10, 0x1E0, 0x80)
        for line, row in enumerate(wrap(text(0x14), "font_speech", 0x1B8)):  # [Verified] a line every 20 px
            battle.text(html, row, x + 0x94, y + 0x14 + line * 20, "left", "font_speech")
        for line, row in enumerate(wrap(text(8), "font_system", 200)):
            battle.text(html, row, x - 4 + 100, y + 0xC0 + line * 20, "center", "font_system")


def monster_pictures(server, html, *_):
    """[Read] 0x00139100 → 0x00139e90 (`img_mimpics`, data 0x002f9810; "information about the monster" screen): the
    portrait texture (+0x64, 256×256) is drawn twice at 350×350 on the bottom edge: the first (0x00223cc8)
    on the left, mirrored, the second (0x00223de8) on the right, to the right of the edge. They slide in for `+0x6c` ms
    after
    the instant `+0x68` (offset 350 → 0). [Verified] against `mon1` (sliding finished)."""
    data = 0x2F9810
    texture = server.word(data + 0x64)
    if not texture:
        return
    start, duration, now = server.word(data + 0x68), server.word(data + 0x6C), server.word(0x318E48)
    offset = 0
    if now < start + duration and duration:
        offset = 350 - (now - start) * 350 // duration
    screen_width, screen_height, size = 1024, 768, 350  # [Read] DAT_0032e018/1a (4:3)
    top = screen_height - size
    html.append(f"<div style='position:absolute;left:{-offset}px;top:{top}px;width:{size}px;height:{size}px;"
                "transform:scaleX(-1)'>")
    runtime_piece(server, html, texture, (0, 0, 256, 256), 0, 0, size)
    html.append("</div>")
    runtime_piece(server, html, texture, (0, 0, 256, 256), screen_width + offset - size, top, size)


def opening_scroll(server, html, *_):
    """[Read] 0x0013ed08 → 0x0013f940 (`img_openingscroll`, data 0x002f99c8): +0xe0 pieces of `Scroll.png` (texture
    +0xec), each with crop at +0xc8 + 8*i and absolute position (x, y, width) at +0x80 + 8*i. The opening of the
    scroll is an animation (the pieces change from frame to frame): here the captured state is drawn."""
    data = 0x2F99C8
    for index in range(server.word(data + 0xE0)):
        source = struct.unpack("<4h", server.read(data + 0xC8 + 8 * index, 8))
        x, y, width, _ = struct.unpack("<4h", server.read(data + 0x80 + 8 * index, 8))
        runtime_piece(server, html, server.word(data + 0xEC), source, x, y, width)


_FONT_NAMES = {}


def font_wrapper(server, inner):
    """[Read] The text functions (0x00229688) receive the inner object of the font, which the container (with the
name at +0)
    holds at +0x10: it is searched in memory (only once per object). Returns the address of the container."""
    if inner not in _FONT_NAMES:
        pattern, found = struct.pack("<I", inner), 0
        for base in range(0, 0x2000000, 0x10000):
            block = server.read(base, 0x10000 + 4)
            at = block.find(pattern)
            while at >= 0 and not found:
                if at % 4 == 0 and base + at >= 0x10:
                    try:
                        if battle.wide_string(server, server.word(base + at - 0x10)).startswith("font_"):
                            found = base + at - 0x10
                    except (struct.error, ValueError):
                        pass
                at = block.find(pattern, at + 1)
            if found:
                break
        _FONT_NAMES[inner] = found
    return _FONT_NAMES[inner]


def rumor_list(server, html, x, y, width, height):
    """[Read] 0x00158518 → 0x00159150 (`img_rumorlist`, data 0x002fa060): entries (pointers) at +0x50, first +0x60,
how many +0x64,
    chosen +0x68; every entry has the name (key, +8) and the price (+0x20). Row 26 high from y-1; name at x+0x1c, price
    ("Free"
    or "N Gold", `[FREE]`/`[NGOLD]`) at x+0x140; `font_system`, or `font_system_gray` if the hero has less gold (+0x80);
    on the chosen one (with the pad) the bar of `bmp_skin_battlemisc` (0,206,200,50) at half opacity."""
    data = 0x2FA060
    first, count, chosen = struct.unpack("<3i", server.read(data + 0x60, 12))
    entries = server.word(data + 0x50)
    hero = current_hero(server)
    gold = struct.unpack("<i", server.read(hero + 0x80, 4))[0] if hero else 0
    for index in range(first, first + count):
        entry = server.word(entries + 4 * index)
        top = y + (index - first) * 26 - 1
        price = struct.unpack("<i", server.read(entry + 0x20, 4))[0]
        font = "font_system" if price <= gold else "font_system_gray"
        if server.word(0x34145C) == 1 and index == chosen:
            blit(html, "bmp_skin_battlemisc", (0, 206, 200, 50), x - 12, top - 2, 400, 26, 0.5)
        battle.text(html, translate(battle.wide_string(server, server.word(entry + 8))), x + 0x1C, top, "left", font)
        cost = translate("[FREE]") if price < 1 else translate("[NGOLD]").replace("%d", str(price))
        battle.text(html, cost, x + 0x140, top, "left", font)


def quest_reward(server, html, x, y, width, height):
    """[Read] 0x0013fb40 → 0x00142028 (`img_questreward`, data 0x002f9ac0): entries of 0x44 bytes between +0x48 and
+0x4c; for each
    the 24×24 background `bmp_skin_dlgchar` (crop 0x1d5,0xc1) and the icon (texture +0x14, crop +0x28/+0x2c/+0x30/+0x34,
    +0x38 wide) at (+0x20, +0x24), then the text +0xc (font +0x10) at (+0x18, +0x1c), all relative to the widget."""
    first, last = struct.unpack("<2I", server.read(0x2F9AC0 + 0x48, 8))
    for record in range(first, last, 0x44):
        half = lambda offset: struct.unpack("<h", server.read(record + offset, 2))[0]
        icon_x, icon_y = x + half(0x20), y + half(0x24)
        blit(html, "bmp_skin_dlgchar", (0x1D5, 0xC1, 24, 24), icon_x, icon_y, 24)
        runtime_piece(server, html, server.word(record + 0x14), tuple(half(k) for k in (0x28, 0x2C, 0x30, 0x34)),
                      icon_x, icon_y, half(0x38))
        text_pointer = server.word(record + 0xC)
        label(server, html, font_wrapper(server, server.word(record + 0x10)), battle.wide_string(server, text_pointer) if text_pointer else "",
              x + half(0x18), y + half(0x1C), 300, 0x801, 24)


def conversation(server, html, x, y, width, height):
    """[Read] 0x00109a10 → 0x0010b0c8 (`img_conversationbg`, data at 0x002f8e88): background (+0xbe..+0xc4) from the
texture
    chosen by the program (`Assets\\Conversations\\Conv_*.jpg`), portraits on the left (+0x94) and on the right (+0x98)
    of 256 or 512
    pixels (+0x9c/+0x9d; the right one is mirrored [Hypothesis]), then the balloon of `SpeechBubble.png` (0, 0, 480x128)
    at
    (+0xc6, +0xc8), with the tail on the right if +0x64 is 1. Text: rows `+0x6c` (page +0x84 by 4), the current row
    (+0x88) shows only the first +0x60+1 characters; in `font_speech`, at (+0x14, +10), row height of the font.
    The wrapping is already in the rows. Not drawn: gradients above and below, arrow of mode 4."""
    data = 0x2F8E88
    half = lambda offset: struct.unpack("<h", server.read(data + offset, 2))[0]
    mode = server.word(data + 0x4C)
    background = server.word(0x2F5428)
    if background:
        path, total = runtime_texture(server, background)  # the extracted file is at half resolution: the sizes of the texture are used
        for suffix in (".jpg", ".png"):
            try:
                url, _ = asset_picture(path + suffix)
            except FileNotFoundError:
                continue
            stretched(html, url, (half(0xBE), half(0xC0), half(0xC2), half(0xC4)), total, x + half(0xA6),
                      y + half(0xA8), half(0xAA), round(half(0xC4) * half(0xAA) / half(0xC2)))
            break
    if not mode:
        return
    for texture_pointer, right in ((0x94, False), (0x98, True)):
        texture = server.word(data + texture_pointer)
        if not texture:
            continue
        path, _ = runtime_texture(server, texture)
        big = server.read(data + 0x9C + right, 1)[0]
        side = 512 if big else 256
        left = x + (512 if big else 768) if right else x
        top = y if big else y + 0x100
        if right:
            html.append(f"<div style='position:absolute;left:{left}px;top:{top}px;width:{side}px;height:{side}px;"
                        "transform:scaleX(-1)'>")
            piece(html, path, (0, 0, 256, 256), 0, 0, side, side)
            html.append("</div>")
        else:
            piece(html, path, (0, 0, 256, 256), left, top, side, side)
    bubble_x, bubble_y = x + half(0xC6), y + half(0xC8)
    flip = server.word(data + 0x64) == 1
    if flip:
        html.append(f"<div style='position:absolute;left:{bubble_x}px;top:{bubble_y}px;width:480px;height:128px;"
                    "transform:scaleX(-1)'>")
        piece(html, "Assets/Graphics/SpeechBubble.png", (0, 0, 480, 128), 0, 0)
        html.append("</div>")
    else:
        piece(html, "Assets/Graphics/SpeechBubble.png", (0, 0, 480, 128), bubble_x, bubble_y)
    base, page, current, typed = server.word(data + 0x6C), server.word(data + 0x84), server.word(data + 0x88), \
        server.word(data + 0x60)
    top = bubble_y + 10
    for line in range(current + 1):
        pointer = server.word(base + 4 * (page * 4 + line))
        value = battle.wide_string(server, pointer) if pointer else ""
        if line == current:
            value = value[:typed + 1]
        battle.text(html, value, bubble_x + 0x14, top, "left", "font_speech")
        top += struct.unpack("<h", server.read(server.word(0x2F5430) + 6, 2))[0]  # row height of the font


def tutorial(server, html, x, y, width, height):
    """[Read] 0x001df9a8 (`img_tutorial`, data at 0x002ff9b0): +0x10dc phase (0 enters, 1 the text appears, 2 still),
+0x48
    title, +0x4c lines (+0xcc how many). From `InteractiveTutorial.png`: box (0, 246, 512x186) stretched to 768 at
    (x+240, y+492) and advisor (0, 0, 332x245) at 412 at (x-20, y+463); title (font_button) at (x+350, y+492), lines
    (font_system) at (x+366, y+530), then "Continue" on the right at (x+1000, y+683) preceded by the button. The heights
    are
    proportional ([Hypothesis]); phase 0 is not drawn; the highlighted box (+0x10f0) is."""
    data = 0x2FF9B0
    if server.word(data + 0x10DC) not in (1, 2):
        return
    path = "Assets/Graphics/InteractiveTutorial.png"
    piece(html, path, (0, 0xF6, 0x200, 0xBA), x + 0xF0, y + 0x1EC, 0x300, round(0xBA * 1.5))
    piece(html, path, (0, 0, 0x14C, 0xF5), x - 0x14, y + 0x1CF, 0x19C, round(0xF5 * 0x19C / 0x14C))
    string = lambda offset: battle.wide_string(server, server.word(data + offset)) if server.word(data + offset) else ""
    battle.text(html, string(0x48), x + 0x15E, y + 0x1EC, "left", "font_button")
    for index in range(server.word(data + 0xCC)):
        battle.text(html, string(0x4C + 4 * index), x + 0x16E, y + 0x212 + index * 20, "left", "font_system")
    if server.read(data + 0x10F0, 1)[0] and server.word(data + 0x10DC) == 2:
        # highlighted box: shine (0, 0x1b5, 300x75) around (+0x10f2, +0x10f4, +0x10f6 x +0x10f8); pulses with the scale
        # +0x10fc
        scale = struct.unpack("<f", server.read(data + 0x10FC, 4))[0]
        rx, ry, rw, rh = struct.unpack("<4h", server.read(data + 0x10F2, 8))
        grow = min(int(rw * scale) - rw, int(rh * scale) - rh)
        piece(html, path, (0, 0x1B5, 300, 0x4B), x + rx - grow, y + ry - grow, rw + 2 * grow)
    if server.word(data + 0x10DC) == 2 and server.read(server.word(data + 0x44) + 0x1D, 1)[0]:  # "Continue" only at phase 2
        pad = server.word(0x34145C) == 1
        text_ = translate("[PRESSCONT]" if pad else "[CLICKCONT]")
        battle.text(html, text_, x + 1000, y + 0x2AB, "right", "font_small", server.word(0x2F658C) / 255)  # pulsing alpha
        if pad:
            named_graphic(html, "img_gamepad_a", x + 0x3CC - battle.measure(text_, "font_small"), y + 0x2A9, 24)


def help_box(server, html, rect, texts, fonts_=("font_system_dark", "font_small"), step=None):
    """The help box next to a list ([Read] 0x00143ab0, 0x001498f8, 0x00147ac0): dark background at 80%,
    border of the colour of 0x0023cec0, title at +5 and lines from +35 every 20 (or, with `step`, every `step` from the
    title), centred.
    `texts`: addresses of the pointers."""
    x, y, width, height = struct.unpack("<4h", server.read(rect, 8))
    blit(html, "bmp_skin_buttmisc", (462, 0, 50, 50), x, y, width, height, 0.8)
    for left, top, wide, tall in ((1, 1, width - 3, 1.6), (1, height - 2, width - 3, 1.6),
                                  (1, 1, 1.6, height - 3), (width - 2, 1, 1.6, height - 3)):
        html.append(f"<div style='position:absolute;left:{x + left}px;top:{y + top}px;width:{wide}px;"
                    f"height:{tall}px;background:rgb(100,180,240)'></div>")
    for row, address in enumerate(texts):
        value = server.word(address)
        if value:
            top = 5 + step * row if step else 35 + (row - 1) * 20 if row else 5
            battle.text(html, battle.wide_string(server, value), x + width // 2, y + top, "center",
                        fonts_[1 if row else 0])


def ability_help(data, visible, pad_flag, rect, title, subtitle, first_count, first_lines, second_title, second_count,
                 second_lines):
    """Help box of the skills, [Read] 0x00131318 (`img_help_lu`, data 0x002f9478) and 0x00101320 (`img_help_bs`,
    data 0x002f8100, the skill points screen): same drawing, fields at different offsets. Visible if `visible` (and,
    with the pad, `pad_flag`); rectangle (x, y, width, height) at `rect`; background and border as `help_box`. Centred:
    title
    (`font_button`) at y+6, subtitle (`font_system_dark`) at y+0x2e, lines (`font_small`, every 24 from y+0x4c), then
    the second
    subtitle 12 pixels below and its lines (from 0x2a below the last line)."""
    def draw(server, html, *_):
        if not server.word(data + visible) or (server.word(0x34145C) == 1 and not server.read(data + pad_flag, 1)[0]):
            return
        x, y, width, height = struct.unpack("<4h", server.read(data + rect, 8))
        blit(html, "bmp_skin_buttmisc", (462, 0, 50, 50), x, y, width, height, 0.8)
        for left, top, wide, tall in ((1, 1, width - 3, 1.6), (1, height - 2, width - 3, 1.6),
                                      (1, 1, 1.6, height - 3), (width - 2, 1, 1.6, height - 3)):
            html.append(f"<div style='position:absolute;left:{x + left}px;top:{y + top}px;width:{wide}px;"
                        f"height:{tall}px;background:rgb(100,180,240)'></div>")
        string = lambda offset: battle.wide_string(server, server.word(data + offset)) if server.word(data + offset) else ""
        centre = x + width // 2
        battle.text(html, string(title), centre, y + 6, "center", "font_button")
        battle.text(html, string(subtitle), centre, y + 0x2E, "center", "font_system_dark")
        top = y + 0x4C
        for index in range(server.word(data + first_count)):
            battle.text(html, string(first_lines + 4 * index), centre, top, "center", "font_small")
            top += 0x18
        battle.text(html, string(second_title), centre, top + 0xC, "center", "font_system_dark")
        top += 0x2A
        for index in range(server.word(data + second_count)):
            battle.text(html, string(second_lines + 4 * index), centre, top, "center", "font_small")
            top += 0x18
    return draw


level_help = ability_help(0x2F9478, 0x4C, 0xCC, 0x54, 0x88, 0x8C, 0xA4, 0x90, 0xAC, 0xC4, 0xB0)
stats_help = ability_help(0x2F8100, 0x48, 0xA4, 0x50, 0x58, 0x5C, 0x74, 0x60, 0x7C, 0x94, 0x80)


def help_shown(server, data, flag, pad_flag):
    return server.read(data + flag, 1)[0] and (server.word(0x34145C) != 1 or server.read(data + pad_flag, 1)[0])


def choice_list(data, pad_flag, rows):
    """[Read] 0x00143ab0 (mounts, 0x002f9b18) and 0x001498f8 (spells, 0x002f9c60): +0x48/+0x4c the two columns,
    +0x50 entries of 0x30 bytes (two texts), +0x60 first, +0x64 how many, +0x68 chosen. Help box: +0x6c and
    `pad_flag`, size at +0x74, title and `rows` lines from +0x7c."""
    def draw(server, html, x, y, width, height):
        column1, column2 = (struct.unpack("<H", server.read(data + o, 2))[0] for o in (0x48, 0x4C))
        entries = server.word(data + 0x50)
        first, count, chosen = struct.unpack("<3i", server.read(data + 0x60, 12))
        for row in range(count):
            top = y + row * 26 + 8
            if first + row == chosen and server.word(0x34145C) == 1:
                blit(html, "bmp_skin_battlemisc", (0, 206, 200, 50), x - 12, top - 2, 400, 26, 0.5)
            for column, offset in ((column1, 0), (column2, 4)):
                text_ = server.word(entries + (first + row) * 0x30 + offset)
                if text_:
                    battle.text(html, battle.wide_string(server, text_), x + column, top, "left", "font_system")
        if help_shown(server, data, 0x6C, pad_flag):
            help_box(server, html, data + 0x74, [data + 0x7C + 4 * i for i in range(rows + 1)])
    return draw


def grid_board(server, html, x, y, width, height):
    """The grid inside the minigame screens: gems and cursor as in battle_screen."""
    grid = server.word(battle.gp_global(server, 0x1A87D0))
    cells = server.read(grid, 8 * 9 * 8)
    battle.board(server, html, cells)
    battle.cursor(server, html, cells)
    battle.live_effects(server, html)
    battle.lightning(server, html)


def rune_list(server, html, x, y, width, height):
    """[Read] 0x00147ac0 (`img_runelist`, 0x002f9bb0): +0x48 column, +0x4c entries of 0x30 bytes (+0 text, +0xc -1
for the
    headers), +0x60 first, +0x64 how many, +0x68 pointed, +0x6c/+0x70/+0x74 runes placed."""
    data = 0x2F9BB0
    column = struct.unpack("<H", server.read(data + 0x48, 2))[0]
    entries = server.word(data + 0x4C)
    first, count, chosen, *used = struct.unpack("<6i", server.read(data + 0x60, 24))
    font_of = lambda address: battle.wide_string(server, address)
    plain, heading, marked = font_of(0x2DADA8), font_of(0x2DAE10), font_of(0x2DAE38)
    for row in range(count):
        index = first + row
        top = y + row * 26 + 8
        if index == chosen and server.word(0x34145C) == 1:
            blit(html, "bmp_skin_battlemisc", (0, 206, 200, 50), x - 12, top - 2, 400, 26, 0.5)
        entry = entries + index * 0x30
        text_ = server.word(entry)
        if not text_:
            continue
        value = battle.wide_string(server, text_)
        if struct.unpack("<i", server.read(entry + 0xC, 4))[0] < 0:
            battle.text(html, value, x + 175, top, "center", heading)
        else:
            battle.text(html, value, x + column, top, "left", marked if index in used else plain)
    if help_shown(server, data, 0x90, 0xAC):
        help_box(server, html, data + 0x98, [data + 0xA0 + 4 * i for i in range(3)])


def location_popup(server, html, *_):
    """[Read] 0x00101fc8 (`img_campaignpopup`): pieces already positioned at 0x002f81a8 (+0x50 how many, 0x90 bytes
each from
    +0x54: type, x, y, width, height, +0xf chosen, +0x10 text). Types 9..11 frame; 0..8 entries with icon."""
    count = struct.unpack("<h", server.read(0x2F81F8, 2))[0]
    for i in range(count):
        entry = 0x2F81FC + i * 0x90
        kind, x, y, width, height = struct.unpack("<i4h", server.read(entry, 12))
        item = kind < 9
        top, tall = (461 if server.read(entry + 0xF, 1)[0] else 434, 26) if item else (396 + 16 * (kind - 9), height)
        # the entry bar, 26 high, is stretched over the height of the entry (ninth argument of 0x001f6ba0, [Verified])
        if width == 256:
            blit(html, "bmp_skin_buttmisc", (256, top, 256, tall), x, y, 256, height)
        else:  # left, repeated centre, right
            middle = (width >> 6) - 3
            blit(html, "bmp_skin_buttmisc", (256, top, 128, tall), x, y, 128, height)
            for n in range(middle):
                blit(html, "bmp_skin_buttmisc", (384, top, 64, tall), x + 128 + 64 * n, y, 64, height)
            blit(html, "bmp_skin_buttmisc", (448, top, 64, tall), x + 128 + 64 * max(middle, 0), y, 64, height)
        if item:
            icon = (256, 281, 306, 331, 356, 381, 406, 431, 456)[kind]
            blit(html, "bmp_skin_buttmisc", (icon, 488, 24, 24), x + 12, y + 2, 24, 24)
            battle.text(html, battle.wide_string(server, entry + 0x10), x + 40, y - 1, "left", "font_button")


USER_GRAPHICS = {"img_campaignpopup": location_popup, "img_shoplist": shop_list,
                 "img_mountlist": choice_list(0x2F9B18, 0x94, 5),
                 "img_spelllist": choice_list(0x2F9C60, 0x88, 2),
                 "img_runelist": rune_list, "img_grid": grid_board, "img_tutorial": tutorial,
                 "img_conversationbg": conversation, "img_openingscroll": opening_scroll,
                 "img_questreward": quest_reward, "img_help_lu": level_help, "img_help_bs": stats_help, "img_mimpics": monster_pictures,
                 "img_companions": companion_banner, "img_rumorlist": rumor_list,
                 "img_pmsg": lambda server, html, *_: battle.messages(server, html),
                 "img_gamechar0": lambda server, html, *_: battle.panel(server, html, 0, server.read(battle.record_address(server, 0), 0xA8)),
                 "img_gamechar1": lambda server, html, *_: battle.panel(server, html, 1, server.read(battle.record_address(server, 1), 0xA8)),
                 "img_getquestlist": quest_list,
                 "img_backdrop_fading": backdrop_fading, "img_mist": mist, "img_large_hero": hero_sheet,
                 "img_large_hero2": lambda server, html, x, y, w, h: hero_sheet(server, html, x, y, w, h, 1),
                 "img_small_hero": hero_header, "img_herodetails": hero_details, "img_campaign_map": lambda server, html, *a: (campaign_map(server, html, *a), travel_arrows(server, html, *a))[0],
                 "img_questpic": quest_box, "img_credits": credits.draw, "img_tmsg_map": lambda *a: map_messages(*a), "img_tmsg": battle.minigame_messages,
                 "img_psys": lambda server, html, *_: battle.particles(server, html)}


def map_messages(server, html, *_):
    """[Read] 0x001375f0 (`img_tmsg_map`): list of the map view (0x002f9620) at +0x64..+0x68, entries of 0x34 bytes
with the
    same scheme as the battle messages (+4 text, +8 colour -> font with 0x00136c60, +0x1c/+0x20 position, +0x2c
    transparency); drawn with 0x002296e8 (x = centre of the text)."""
    for entry in battle.vector(server, 0x2F9620 + 0x64, 0x34):
        string, colour = struct.unpack_from("<Ii", entry, 4)
        x, y, alpha = struct.unpack_from("<2i", entry, 0x1C) + struct.unpack_from("<i", entry, 0x2C)
        font = battle.MESSAGE_FONTS[colour if 0 <= colour < len(battle.MESSAGE_FONTS) else 6]
        battle.text(html, battle.wide_string(server, string), x, y, "center", font, alpha / 255)


def game_help(server, html, *_):
    """[Read] 0x00119858 (`img_help_gm`, data `GameMenu` 0x002f9098): battle help box, visible if +0x9c (with the pad
    +0x114) is on and the text at +0xe4 is not empty; rectangle at +0xa4 (x, y, width, height at 16 bit), state at
    +0xa0. [Verified]
    only for the help of a spell (state 10..29, capture `hg2`): background and border as `help_box`, title (+0xe4,
    `font_system_dark`)
    centred at y+2, then the non-empty lines +0xec, +0xf0, +0xf4, +0xf8, +0xfc, +0x100 (`font_small`) centred (in the
    capture they appear centred: [Hypothesis] the branch with +0x24 different from 1 of `FUN_0021b470`), the first at
    y+0x20,
    the others every 26. States 0/1 (list of the seven skills) and 2..9 (other helps) are not reconstructed."""
    data = 0x2F9098
    pad = server.word(0x34145C) == 1
    if not server.read(data + (0x114 if pad else 0x9C), 1)[0] or not server.word(data + 0xE4):
        return
    state = server.word(data + 0xA0)
    if not 10 <= state < 30:
        return
    x, y, width, height = struct.unpack("<4h", server.read(data + 0xA4, 8))
    blit(html, "bmp_skin_buttmisc", (462, 0, 50, 50), x, y, width, height, 0.8)
    for left, top, wide, tall in ((1, 1, width - 3, 1.6), (1, height - 2, width - 3, 1.6),
                                  (1, 1, 1.6, height - 3), (width - 2, 1, 1.6, height - 3)):
        html.append(f"<div style='position:absolute;left:{x + left}px;top:{y + top}px;width:{wide}px;"
                    f"height:{tall}px;background:rgb(100,180,240)'></div>")
    battle.text(html, battle.wide_string(server, server.word(data + 0xE4)), x + width // 2, y + 2, "center", "font_system_dark")
    shown = 0
    for offset in (0xEC, 0xF0, 0xF4, 0xF8, 0xFC, 0x100):
        value = server.word(data + offset)
        text = battle.wide_string(server, value) if value else ""
        if text:
            shown += 1
            battle.text(html, text, x + width // 2, y + 2 + 4 + shown * 26, "center", "font_small")


def travel_arrows(server, html, x, y, width, height):
    """[Read] 0x001376e0 (end): with view (0x002f9620) +0xb0 on, around the hero's node an arrow
    (`bmp_skin_battlemisc` 480,0 32x32, rotated by -angle) for every angle (float) of vector +0xb4..+0xb8, at distance
    r = counter/2 + 40 (counter at 0x002f5614: +2 at every drawing, from 0 to 66): x = r·sin, y = -r·cos (angle =
    direction from north, clockwise), minus 12 pixels."""
    import math
    from map_draw import MAP_VIEW, features, HERO, CITY, MAP_MANAGER
    if not server.read(MAP_VIEW + 0xB0, 1)[0]:
        return
    begin, end = struct.unpack("<2I", server.read(MAP_VIEW + 0xB4, 8))
    scroll_x, scroll_y = struct.unpack("<2i", server.read(MAP_VIEW + 0x4C, 8))
    manager = server.word(MAP_MANAGER)
    if end <= begin:
        return
    # [Hypothesis] the node is the city where the hero is (verified with Bartonia); elsewhere, the hero's position.
    location = server.word(current_hero(server) + 0x1B8)
    cities = server.word(server.word(0x2F5998))
    spot = None
    for o in features(server, manager):
        raw = server.read(o, 0x100)
        kind = struct.unpack_from("<I", raw, 0x30)[0]
        if kind == CITY and server.word(cities + struct.unpack_from("<I", raw, 0x74)[0] * 0x480) == location:
            spot = struct.unpack_from("<2h", raw, 0xC)
            break
        if kind == HERO and spot is None:
            spot = struct.unpack_from("<2h", raw, 0xC)
    if spot is None:
        return
    hx, hy = spot
    radius = server.word(0x2F5614) // 2 + 0x28
    url, total_w, total_h = picture("bmp_skin_battlemisc")
    for angle in struct.unpack(f"<{(end - begin) // 4}f", server.read(begin, end - begin)):
        left = hx - (scroll_x - x) + int(radius * math.sin(angle)) - 12
        top = hy - (scroll_y - y) - int(radius * math.cos(angle)) - 12
        stretched(html, url, (480, 0, 32, 32), (total_w, total_h), left, top, 24, 24, 0.55)
        html[-1] = html[-1].replace("<div style='", f"<div style='transform:rotate({-angle:.4f}rad);", 1)


def graphic(server, html, missing, address, x, y, width, height):
    """Draws the graphic at the given address, stretched to the widget's size ([Read] 0x00233590): image, first
    frame of an animation, program graphic or placeholder."""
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
    source = tuple(int(entry[k]) for k in ("x", "y", "width", "height"))
    # background and rules of the minigames keep the same bitmap name, but the program loads different files into it
    chosen_by_program = entry["bitmap"] in ("bmp_skin_backdrop", "bmp_rules")
    try:
        if chosen_by_program:
            raise FileNotFoundError
        url, total_w, total_h = picture(entry["bitmap"])
    except FileNotFoundError:
        # bitmaps whose file is chosen by the program: graphic +0x14, bitmap +0x14, texture with the path at +8
        texture = server.word(server.word(server.word(address + 0x14) + 0x14))
        path = battle.wide_string(server, texture + 8)
        url, (total_w, total_h) = asset_picture(path if path.lower().endswith(".png") else path + ".png")
        scale = 2 if source[0] + source[2] > total_w or source[1] + source[3] > total_h else 1  # saved at half
        stretched(html, url, source, (total_w * scale, total_h * scale), x, y, width, height)
        return
    stretched(html, url, source, (total_w, total_h), x, y, width, height)


def wrap(value, font, width):
    """The lines of a text in a box: wraps on spaces when the line exceeds the width."""
    measure = lambda t: battle.measure(t, font)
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
    return lines


def label(server, html, font_address, value, x, y, width, flags, tall):
    """[Read] 0x0022a068: flag 4 centred, 2 right; 0x10 vertically centred, 0x20 at the bottom; without flag 0x800
    it wraps within the width and keeps at most the lines that fit in the height (at least one, at most 32)."""
    if not font_address or not value:
        return
    font = battle.wide_string(server, server.word(font_address))
    if font not in battle.fonts():
        return
    align = "center" if flags & 4 else "right" if flags & 2 else "left"
    anchor = x + {"left": 0, "center": width // 2, "right": width}[align]
    height = max(struct.unpack("<h", server.read(server.word(font_address + 0x10) + 6, 2))[0], 1)  # line height
    lines = [value] if flags & 0x800 else wrap(value, font, width)[:max(min(tall // height, 32), 1)]
    if flags & 0x10:
        y += tall // 2 - (height * len(lines) >> 1)
    elif flags & 0x20:
        y += tall - ((height * len(lines) >> 1) + 1)
    for i, line in enumerate(lines):
        if line:
            battle.text(html, line, anchor, y + i * height, align, font)


def edit_box(server, html, missing, address, x, y, width, height):
    """[Read] 0x002285a8 (cEditor): background +0x64; with the pad, if +0x5c is not empty, the button icon +0x294
(size
    +0x298..+0x29e) moves the text by +0x29c. The text is in the buffer at +0x88, in the font of +0x80, with margins
    +0x78/+0x7a and options +0x84. The blinking cursor (+0x2a0) is not drawn."""
    half = lambda offset: struct.unpack("<h", server.read(address + offset, 2))[0]
    graphic(server, html, missing, server.word(address + 0x64), x, y, width, height)
    if server.word(0x34145C) == 1 and server.word(address + 0x5C) and server.word(address + 0x294):
        if battle.wide_string(server, server.word(address + 0x5C)):
            graphic(server, html, missing, server.word(address + 0x294), x + half(0x298), y + half(0x29A),
                    half(0x29C), half(0x29E))
            x += half(0x29C)
    margin_x, margin_y = half(0x78), half(0x7A)
    text_ = battle.wide_string(server, address + 0x88)
    font = battle.wide_string(server, server.word(server.word(address + 0x80)))
    if server.word(0x34145C) == 1 and half(6) == 2 and text_ and font in battle.fonts():
        # cursor: covers the last character (at least 8 pixels); it blinks, here it is always shown
        kept = text_[:max(half(0x7C), 0) or len(text_)]
        before = battle.measure(kept[:-1], font) if kept[:-1] else 0
        graphic(server, html, missing, server.word(address + 0x2A0), x + margin_x + before, y,
                max(battle.measure(kept, font) - before, 8), height)
    label(server, html, server.word(address + 0x80), text_, x + margin_x,
          y + margin_y, width - 2 * margin_x, server.word(address + 0x84), height - 2 * margin_y)


def drop_list(server, html, missing, address, x, y, width, height, gamepad=False):
    """[Read] 0x00227868 (cDropList): graphic per state (+0x6c), chosen entry (+0x92) centred in height; open
    (state 2): head, entries +0xf8 high (+0x90 the pointed one) and bottom. +0x98 the texts, +0xfc/+0xfe the margins."""
    half = lambda offset: struct.unpack("<h", server.read(address + offset, 2))[0]
    state, enabled = half(6), server.read(address + 1, 1)[0]
    base = 0x78 if not enabled else 0x6C + 4 * state if 0 <= state <= 2 else None
    if base:
        graphic(server, html, missing, server.word(address + base), x, y, width, height)
    left, margin = half(0xFC), half(0xFE)
    item = lambda index: battle.wide_string(server, server.word(address + 0x98 + 4 * index))
    shift = 0
    if gamepad:  # cGamepadDropList ([Read] 0x0021ee30): button icon at +0x114, the rest moves by +0x11c
        if enabled:
            graphic(server, html, missing, server.word(address + 0x114), x + half(0x118), y + half(0x11A),
                    half(0x11C), half(0x11E))
        shift = half(0x118) + half(0x11C)

    def row(font, index, top, tall, flags=0x810):
        label(server, html, server.word(address + font), item(index), x + shift + left, top,
              width - 2 * left, flags, tall)

    if half(0x92) >= 0:
        if gamepad:  # [Read] flag 0x801: aligned at the top, at +0xfe from the edge
            row(0x64, half(0x92), y + margin, height, 0x801)
        else:
            row(0x64, half(0x92), y + margin, height - 2 * margin)
    if state == 2:
        edge, line = half(0xFA), half(0xF8)
        top = y + height
        x += shift
        graphic(server, html, missing, server.word(address + 0x7C), x, top, width, edge)
        top += edge
        for index in range(half(0x8E)):
            chosen = index == half(0x90)
            graphic(server, html, missing, server.word(address + (0x88 if chosen else 0x84)), x, top, width, line)
            row(0x68 if chosen else 0x64, index, top + 1, line)
            top += line
        graphic(server, html, missing, server.word(address + 0x80), x, top, width, edge)


def window(server, html, missing, address, ox, oy, names):
    raw = server.read(address, 0xC0)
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
        label(server, html, word(0x64), value, x, y, width, word(0x68), height)
    elif kind in (DROP_LIST, GAMEPAD_DROP_LIST):
        drop_list(server, html, missing, address, x, y, width, height, kind == GAMEPAD_DROP_LIST)
    elif kind == EDIT_BOX:
        edit_box(server, html, missing, address, x, y, width, height)
    elif kind in (BUTTON, TEXT_BUTTON):
        if 0 <= state <= 3:
            graphic(server, html, missing, word(0x6C + 4 * state), x, y, width, height)
        if kind == TEXT_BUTTON:
            label(server, html, word(0x84), value, x, y + half(0x8C) + 1 + (state == 2), width, word(0x88), height)
    elif kind == DOUBLE_TEXT_BUTTON:  # [Read] cDoubleTextButton 0x00234738: like a button, plus two texts (+0x24 and +0x94)
        if 0 <= state <= 3:
            graphic(server, html, missing, word(0x6C + 4 * state), x, y, width, height)
        for text_pointer, font, dx, dy in ((0x24, 0x84, 0x98, 0x9A), (0x94, 0x90, 0x9C, 0x9E)):
            if word(text_pointer):
                label(server, html, word(font), battle.wide_string(server, word(text_pointer)), x + half(dx),
                      y + half(dy) + 1 + (state == 2), width, 9, height)
    elif kind == CHECK_BOX:  # [Read] 0x00225708: graphics per state (off or on), text after the box
        base = 0x94 if word(0x34) else 0x6C
        if 0 <= state <= 3:
            graphic(server, html, missing, word(base + 4 * state), x, y, half(0x90), height)
        indent = half(0x90) + 4
        label(server, html, word(0x84), value, x + indent, y + half(0x8C), width - indent, word(0x88), height)
    elif kind == VERTICAL_SCROLLBAR:  # [Read] 0x002323c8: track, arrows and square cursor (+0x98 side)
        side, pressed, enabled = half(0x98), half(0x9A), raw[1]
        value_, low, high = (struct.unpack_from("<i", raw, offset)[0] for offset in (0x88, 0x8C, 0x90))
        up = 0x70 if pressed == 0 else 0x6C if low < value_ and enabled else 0x74
        down = 0x7C if pressed == 4 else 0x78 if value_ < high and enabled else 0x80
        graphic(server, html, missing, word(0x64), x, y + side, width, height - 2 * side)
        graphic(server, html, missing, word(up), x, y, side, side)
        graphic(server, html, missing, word(down), x, y + height - side, side, side)
        if state != 3 and enabled:
            thumb = y + half(0xB8) - struct.unpack_from("<h", raw, 10)[0]
            graphic(server, html, missing, word(0x68), x, thumb, side, side)
    elif kind == GAMEPAD_BUTTON and state == 0:
        graphic(server, html, missing, word(0x68), x, y, half(0x7C), height)
        label(server, html, word(0x74), value, x + half(0x80), y + half(0x7E), width - half(0x80), word(0x78), height)
    child = word(0x1C)
    while child:
        window(server, html, missing, child, x, y, names)
        child = server.word(child + 0x10)


class Ram:
    """A copy of the 32 MB of the EE memory, with the same reads as `DebugServer`."""

    def __init__(self, path):
        self.data = Path(path).read_bytes()

    def read(self, address, length):
        return self.data[address:address + length]

    def word(self, address):
        return struct.unpack_from("<I", self.data, address)[0]


def watch():
    """Saves the memory every time the hero's list shows a page not yet seen."""
    server = DebugServer()
    folder = Path("analysis/ui/ram")
    folder.mkdir(parents=True, exist_ok=True)
    seen = []

    def page():
        items = server.word(HERO_DETAILS + 0x68)
        first = server.word(items) if items else 0
        return battle.wide_string(server, first) if first else ""

    shown = None
    while len(seen) < 9:
        name = page()
        if name != shown:
            shown = name
            print(f"pagina aperta: {ascii(name)}", flush=True)
        time.sleep(1)
        if name and name not in seen and page() == name:
            data = b"".join(server.read(address, 0x10000) for address in range(0, 0x2000000, 0x10000))
            if page() != name:
                continue  # page changed during the copy
            seen.append(name)
            (folder / f"hero{len(seen)}.bin").write_bytes(data)
            print(f"salvata hero{len(seen)}.bin: {ascii(name)}", flush=True)


def main():
    if "--watch" in sys.argv:
        watch()
        return
    if "--ram" in sys.argv:
        file = Path(sys.argv[sys.argv.index("--ram") + 1])
        server, out = Ram(file), Path(f"analysis/ui/{file.stem}.html")
    else:
        server, out = DebugServer(), Path("analysis/ui/menu.html")
    html = ["<!DOCTYPE html><meta charset='utf-8'><title>Menu</title>",
            "<body style='margin:0;background:#000'><div style='position:relative;width:1024px;height:768px;"
            "overflow:hidden'>", battle.colour_filters()]
    missing, names = [], []
    window(server, html, missing, server.word(ROOT_WINDOW), 0, 0, names)
    out.parent.mkdir(parents=True, exist_ok=True)
    out.write_text("\n".join(html) + "</div>", encoding="utf-8")
    if "--list" in sys.argv:
        for entry in names:
            print(ascii(entry))
    print("non disegnate:", ", ".join(missing) or "nessuna")
    print("scritto", out.resolve())


if __name__ == "__main__":
    main()
