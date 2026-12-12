#!/usr/bin/env python3
"""Ridisegna in HTML i menu aperti, leggendo dal gioco in esecuzione su PCSX2 l'albero delle finestre.

Uso: py -3.11 tools/menu_screen.py            (scrive analysis/ui/menu.html)
     py -3.11 tools/menu_screen.py --list     (elenca anche i widget nominati)
     py -3.11 tools/menu_screen.py --watch    (a ogni pagina dell'eroe aperta salva la RAM in analysis/ui/ram/;
                                               restare su ciascuna una ventina di secondi; Ctrl+C per finire)
     py -3.11 tools/menu_screen.py --ram FILE (ridisegna da una RAM salvata in analysis/ui/FILE.html)

[Letto] La finestra comune sta in *0x002f7264; i figli si disegnano da +0x1c seguendo il fratello +0x10. Finestra:
+0 visibile (byte), +6 stato (16 bit), +8..+0xe x, y, larghezza, altezza (x e y relative al genitore +0x20,
0x00234d08 e 0x00234cc0), +0x24 testo, +0x28 nome, +0x60 vtable. Le grafiche e i caratteri hanno il proprio nome a
+0, lo stesso di `Assets.xml`. I disegni per classe sono la voce 31 delle vtable (nomi originali dall'RTTI).
Delle grafiche disegnate dal programma (`UserGraphic`) sono ricostruiti il fondo in dissolvenza, la nebbia, la
scheda dell'eroe e la sua lista, la mappa e il riquadro delle missioni (map_draw.py) e le particelle; le altre sono
elencate (quelle della battaglia le disegna battle_screen.py).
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
HERO_DETAILS = 0x2F9318  # dati della lista di `img_herodetails`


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


def blit(html, bitmap, source, x, y, width, height=None, opacity=1.0):
    """Un ritaglio di una bitmap nominata, steso su un quadrato (o sulla misura data)."""
    url, total_w, total_h = picture(bitmap)
    stretched(html, url, source, (total_w, total_h), x, y, width, height or width, opacity)


def hero_header(server, html, x, y, width=None, height=None, player=0):
    """[Letto] 0x001a19e0 (`img_small_hero`): nome, ritratto, classe, livello, oro, esperienza e soglia seguente."""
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
    # [Letto] cHero::vf21 (0x00189d00): soglia del livello seguente nella professione, +0x50 + 4 * livello (fino al 50)
    if level < 50:
        threshold = server.word(entry + 0x50 + 4 * (level + 1))
        battle.text(html, battle.italian("[NEXTLEVEL_N]").replace("%d", str(threshold)), x + 380, y + 124,
                    "right", "font_small_dark")


def hero_sheet(server, html, x, y, width, height, player=0):
    """[Letto] 0x001a20d0 (`img_large_hero`): l'intestazione, le sette abilità e battaglie e vittorie. [Ipotesi] i
    valori sono quelli base (+0x34): il gioco li passa da un metodo che può aggiungere bonus (0x001868e0)."""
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
    """[Letto] 0x0012ba10 (`img_herodetails`), dati a 0x002f9318: +0x50 prima voce, +0x54 voci visibili, +0x58 scelta,
    +0x5c/+0x60/+0x64 colonne, +0x68 voci da 0x30 byte (+0/+4/+8 testi, +0xc -1 = titolo, +0x10/+0x11 colore,
    +0x14 bitmap e +0x18 ritaglio dell'icona, +0x20..+0x2c quattro grafiche). Riquadro di aiuto (+0x78 e, col pad,
    +0xb4): misure a +0x80, titolo e righe da +0x88; con +0x4c uguale a 1 (pagina degli incantesimi) c'è anche
    la riga dei costi in mana (`spell_help`)."""
    first, count, chosen, icon_x = struct.unpack("<4i", server.read(HERO_DETAILS + 0x50, 16))
    name_x, _, second_x = struct.unpack("<3H", server.read(HERO_DETAILS + 0x60, 6))
    items = server.word(HERO_DETAILS + 0x68)
    for row in range(count):
        raw = server.read(items + (first + row) * 0x30, 0x30)
        text1, text2, text3, kind = struct.unpack_from("<3Ii", raw, 0)
        grey, green, bitmap = raw[0x10], raw[0x11], struct.unpack_from("<I", raw, 0x14)[0]
        top = y + row * 26 + 8
        string = lambda address: battle.wide_string(server, address) if address else ""
        if first + row == chosen:  # [Ipotesi] altezza e opacità della barra di selezione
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
            font = "font_system"  # [Letto] con il gamepad la riga scelta è sempre chiara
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
    """[Letto] 0x0012ba10, ramo di +0x4c uguale a 1 (incantesimi): titolo, una riga di quattro costi in mana (icona di
    bmp_skin_dlgchar da 20 pixel e cifra, a passi di 65 da -120 dal centro) e poi le righe di descrizione."""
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
    """Un riquadro «Altre info» della Bottega ([Letto] 0x0014f208): testa, una fascia per riga di descrizione e piede,
    ciascuna in tre pezzi di bmp_skin_dlgmain; poi icona, titolo, nome, prezzo e descrizione."""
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


# L'oggetto indicato (dati +0x68..+0x9c) e, accanto, quello già in uso nello stesso posto (+0xa4..+0xc8).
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
    """[Letto] 0x0014f208 (`img_shoplist`), dati a 0x002f9cf0: +0x48..+0x4c voci da 0x1c byte, +0x58 prima, +0x5c
    visibili, +0x60 scelta, +0xdc controlla l'oro. Voce: +0 tipo (0 intestazione, 1 oggetto, 2 altro), +4 nome, +8
    categoria o indice dell'oggetto, +0x10 requisito (0 nessuno, 1 livello, 2 abilità +0x14), +0x16 valore, +0x18
    prezzo. Con +0x64 acceso si aprono i riquadri «Altre info» (col pad solo se anche +0xe4)."""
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
        if kind == 1:  # l'icona viene dalla tabella degli oggetti (0x28 byte, indice dell'immagine a +0xc)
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
    """[Ipotesi] il gioco chiede a 0x0018bed0 se l'eroe può usare l'oggetto: qui si guarda il requisito della voce."""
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
    """[Letto] 0x0011cc08 (`img_getquestlist`), dati a 0x002f9228: +0x44 prima voce, +0x48 quante, +0x4c scelta, +0x50
    voci da 0x70 byte (+4 icona, +0xc/+0xd/+0xe carattere, +0x10 nome). La scelta è un riquadro bianco."""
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
                        "border:1.6px solid #fff;box-sizing:border-box'></div>")  # un pixel del GS, come le strade
        if 0 <= icon <= 2:
            named_graphic(html, string((0x2D5F10, 0x2D5F30, 0x2D5F50)[icon]), x + 12, top + 8, 20)
        battle.text(html, string(entry + 0x10), x + 36, top + 5, "left", font)


def runtime_texture(server, texture):
    """Percorso e misure di una texture caricata dal programma ([Letto] il puntatore va a un oggetto il cui primo campo
    punta a [larghezza, altezza, ..., percorso a +8])."""
    record = server.word(texture)
    return battle.wide_string(server, record + 8), struct.unpack("<2H", server.read(record, 4))


def runtime_piece(server, html, texture, source, x, y, width):
    """Ritaglio `source` di una texture scelta dal programma, steso a `width` pixel (stessa scala in altezza).
    Il file estratto può essere a metà risoluzione: si usano le misure dichiarate nella texture."""
    path, total = runtime_texture(server, texture)
    try:
        url, _ = asset_picture(path if path.lower().endswith(".png") else path + ".png")
    except FileNotFoundError:
        return
    stretched(html, url, source, total, x, y, width, round(source[3] * width / source[2]))


def companion_banner(server, html, *_):
    """[Letto] 0x00107b80 → 0x001082a8 (`img_companions`, dati 0x002f8c68): per ogni compagno attivato (conteggio a +0x64,
    voci da 0x2c byte a +0x68: record +0, x +4, y +8, alpha +0x10, visibile +0x14, finito +0x15, texture del ritratto
    +0x28), nell'ordine: pannello 192×192 di `bmp_skin_dlgmain` (0x140,0xc1) a (x, y); quattro strisce (0,0xe0,50,20) larghe
    200 a (x-4, y+0xc0), 252 a (x-30, y-30), 232 a (x-20, y-20), 212 a (x-10, y-10); nome (record+4, `font_button`) a
    (x+0x60, y-0x18); ritratto (texture della voce) 128 px a (x+0x11, y+0x30); fumetto (0,0,480,128) di `bmp_speechbubble`
    a (x+0x80, y+10) col discorso (record+0x14, `font_speech`, riquadro 0x1b8×0x6c da (x+0x94, y+0x14), flag 9); descrizione
    (record+8, `font_system`, riquadro 200×200 da (x-4, y+0xc0), flag 0xc). [Verificato] contro `cmp2` (un compagno)."""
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
        for line, row in enumerate(wrap(text(0x14), "font_speech", 0x1B8)):  # [Verificato] riga ogni 20 px
            battle.text(html, row, x + 0x94, y + 0x14 + line * 20, "left", "font_speech")
        for line, row in enumerate(wrap(text(8), "font_system", 200)):
            battle.text(html, row, x - 4 + 100, y + 0xC0 + line * 20, "center", "font_system")


def monster_pictures(server, html, *_):
    """[Letto] 0x00139100 → 0x00139e90 (`img_mimpics`, dati 0x002f9810; schermata «informazioni sul mostro»): la
    texture del ritratto (+0x64, 256×256) è disegnata due volte a 350×350 sul bordo inferiore: la prima (0x00223cc8)
    a sinistra, rispecchiata, la seconda (0x00223de8) a destra, a destra del bordo. Scorrono dentro per `+0x6c` ms dopo
    l'istante `+0x68` (scarto 350 → 0). [Verificato] contro `mon1` (scorrimento concluso)."""
    data = 0x2F9810
    texture = server.word(data + 0x64)
    if not texture:
        return
    start, duration, now = server.word(data + 0x68), server.word(data + 0x6C), server.word(0x318E48)
    offset = 0
    if now < start + duration and duration:
        offset = 350 - (now - start) * 350 // duration
    screen_width, screen_height, size = 1024, 768, 350  # [Letto] DAT_0032e018/1a (4:3)
    top = screen_height - size
    html.append(f"<div style='position:absolute;left:{-offset}px;top:{top}px;width:{size}px;height:{size}px;"
                "transform:scaleX(-1)'>")
    runtime_piece(server, html, texture, (0, 0, 256, 256), 0, 0, size)
    html.append("</div>")
    runtime_piece(server, html, texture, (0, 0, 256, 256), screen_width + offset - size, top, size)


def opening_scroll(server, html, *_):
    """[Letto] 0x0013ed08 → 0x0013f940 (`img_openingscroll`, dati 0x002f99c8): +0xe0 pezzi di `Scroll.png` (texture
    +0xec), ognuno con ritaglio a +0xc8 + 8*i e posizione assoluta (x, y, larghezza) a +0x80 + 8*i. L'apertura del
    rotolo è un'animazione (i pezzi cambiano di fotogramma in fotogramma): qui si disegna lo stato catturato."""
    data = 0x2F99C8
    for index in range(server.word(data + 0xE0)):
        source = struct.unpack("<4h", server.read(data + 0xC8 + 8 * index, 8))
        x, y, width, _ = struct.unpack("<4h", server.read(data + 0x80 + 8 * index, 8))
        runtime_piece(server, html, server.word(data + 0xEC), source, x, y, width)


_FONT_NAMES = {}


def font_wrapper(server, inner):
    """[Letto] Le funzioni di testo (0x00229688) ricevono l'oggetto interno del carattere, che il contenitore (col nome a +0)
    tiene a +0x10: lo si cerca nella memoria (una sola volta per oggetto). Restituisce l'indirizzo del contenitore."""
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
    """[Letto] 0x00158518 → 0x00159150 (`img_rumorlist`, dati 0x002fa060): voci (puntatori) a +0x50, prima +0x60, quante +0x64,
    scelta +0x68; ogni voce ha il nome (chiave, +8) e il prezzo (+0x20). Riga alta 26 da y-1; nome a x+0x1c, prezzo («Gratis»
    o «N Oro», `[FREE]`/`[NGOLD]`) a x+0x140; `font_system`, o `font_system_gray` se l'eroe ha meno oro (+0x80);
    sulla scelta (col pad) la barra di `bmp_skin_battlemisc` (0,206,200,50) a metà opacità."""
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
    """[Letto] 0x0013fb40 → 0x00142028 (`img_questreward`, dati 0x002f9ac0): voci da 0x44 byte tra +0x48 e +0x4c; per ognuna
    il fondo 24×24 `bmp_skin_dlgchar` (ritaglio 0x1d5,0xc1) e l'icona (texture +0x14, ritaglio +0x28/+0x2c/+0x30/+0x34,
    larga +0x38) in (+0x20, +0x24), poi il testo +0xc (carattere +0x10) in (+0x18, +0x1c), tutto relativo al widget."""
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
    """[Letto] 0x00109a10 → 0x0010b0c8 (`img_conversationbg`, dati a 0x002f8e88): sfondo (+0xbe..+0xc4) dalla texture
    scelta dal programma (`Assets\\Conversations\\Conv_*.jpg`), ritratti a sinistra (+0x94) e a destra (+0x98) di 256 o 512
    pixel (+0x9c/+0x9d; il destro è speculare [Ipotesi]), poi il fumetto di `SpeechBubble.png` (0, 0, 480x128) in
    (+0xc6, +0xc8), con la coda a destra se +0x64 vale 1. Testo: righe `+0x6c` (pagina +0x84 per 4), la riga corrente
    (+0x88) mostra solo i primi +0x60+1 caratteri; in `font_speech`, a (+0x14, +10), altezza riga del carattere.
    Il ritorno a capo è già nelle righe. Non disegnati: sfumature sopra e sotto, freccia del modo 4."""
    data = 0x2F8E88
    half = lambda offset: struct.unpack("<h", server.read(data + offset, 2))[0]
    mode = server.word(data + 0x4C)
    background = server.word(0x2F5428)
    if background:
        path, total = runtime_texture(server, background)  # il file estratto è a metà risoluzione: si usano le misure della texture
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
        top += struct.unpack("<h", server.read(server.word(0x2F5430) + 6, 2))[0]  # altezza riga del carattere


def tutorial(server, html, x, y, width, height):
    """[Letto] 0x001df9a8 (`img_tutorial`, dati a 0x002ff9b0): +0x10dc fase (0 entra, 1 il testo appare, 2 fermo), +0x48
    titolo, +0x4c righe (+0xcc quante). Da `InteractiveTutorial.png`: riquadro (0, 246, 512x186) steso a 768 in
    (x+240, y+492) e consigliera (0, 0, 332x245) a 412 in (x-20, y+463); titolo (font_button) a (x+350, y+492), righe
    (font_system) a (x+366, y+530), poi «Continua» a destra in (x+1000, y+683) preceduto dal pulsante. Le altezze sono
    in proporzione ([Ipotesi]); la fase 0 non è disegnata; il riquadro evidenziato (+0x10f0) sì."""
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
        # riquadro evidenziato: lucentezza (0, 0x1b5, 300x75) intorno a (+0x10f2, +0x10f4, +0x10f6 x +0x10f8); pulsa con la scala +0x10fc
        scale = struct.unpack("<f", server.read(data + 0x10FC, 4))[0]
        rx, ry, rw, rh = struct.unpack("<4h", server.read(data + 0x10F2, 8))
        grow = min(int(rw * scale) - rw, int(rh * scale) - rh)
        piece(html, path, (0, 0x1B5, 300, 0x4B), x + rx - grow, y + ry - grow, rw + 2 * grow)
    if server.word(data + 0x10DC) == 2 and server.read(server.word(data + 0x44) + 0x1D, 1)[0]:  # «Continua» solo a fase 2
        pad = server.word(0x34145C) == 1
        text_ = translate("[PRESSCONT]" if pad else "[CLICKCONT]")
        battle.text(html, text_, x + 1000, y + 0x2AB, "right", "font_small", server.word(0x2F658C) / 255)  # alfa che pulsa
        if pad:
            named_graphic(html, "img_gamepad_a", x + 0x3CC - battle.measure(text_, "font_small"), y + 0x2A9, 24)


def help_box(server, html, rect, texts, fonts_=("font_system_dark", "font_small"), step=None):
    """Il riquadro di aiuto accanto a una lista ([Letto] 0x00143ab0, 0x001498f8, 0x00147ac0): fondo scuro all'80%,
    bordo del colore di 0x0023cec0, titolo a +5 e righe da +35 ogni 20 (o, con `step`, ogni `step` dal titolo), centrati.
    `texts`: indirizzi dei puntatori."""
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
    """Riquadro di aiuto delle abilità, [Letto] 0x00131318 (`img_help_lu`, dati 0x002f9478) e 0x00101320 (`img_help_bs`,
    dati 0x002f8100, la schermata dei punti abilità): stesso disegno, campi a scarti diversi. Visibile se `visible` (e,
    col pad, `pad_flag`); rettangolo (x, y, larghezza, altezza) a `rect`; fondo e bordo come `help_box`. Centrati: titolo
    (`font_button`) a y+6, sottotitolo (`font_system_dark`) a y+0x2e, righe (`font_small`, ogni 24 da y+0x4c), poi il secondo
    sottotitolo 12 pixel sotto e le sue righe (da 0x2a sotto l'ultima riga)."""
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
    """[Letto] 0x00143ab0 (cavalcature, 0x002f9b18) e 0x001498f8 (incantesimi, 0x002f9c60): +0x48/+0x4c le due colonne,
    +0x50 voci da 0x30 byte (due testi), +0x60 prima, +0x64 quante, +0x68 scelta. Riquadro di aiuto: +0x6c e
    `pad_flag`, misure a +0x74, titolo e `rows` righe da +0x7c."""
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
    """La griglia dentro le schermate dei minigiochi: gemme e cursore come in battle_screen."""
    grid = server.word(battle.gp_global(server, 0x1A87D0))
    cells = server.read(grid, 8 * 9 * 8)
    battle.board(server, html, cells)
    battle.cursor(server, html, cells)
    battle.live_effects(server, html)
    battle.lightning(server, html)


def rune_list(server, html, x, y, width, height):
    """[Letto] 0x00147ac0 (`img_runelist`, 0x002f9bb0): +0x48 colonna, +0x4c voci da 0x30 byte (+0 testo, +0xc -1 per le
    intestazioni), +0x60 prima, +0x64 quante, +0x68 indicata, +0x6c/+0x70/+0x74 rune messe."""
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
    """[Letto] 0x00101fc8 (`img_campaignpopup`): pezzi già posizionati a 0x002f81a8 (+0x50 quanti, 0x90 byte l'uno da
    +0x54: tipo, x, y, larghezza, altezza, +0xf scelto, +0x10 testo). Tipi 9..11 cornice; 0..8 voci con icona."""
    count = struct.unpack("<h", server.read(0x2F81F8, 2))[0]
    for i in range(count):
        entry = 0x2F81FC + i * 0x90
        kind, x, y, width, height = struct.unpack("<i4h", server.read(entry, 12))
        item = kind < 9
        top, tall = (461 if server.read(entry + 0xF, 1)[0] else 434, 26) if item else (396 + 16 * (kind - 9), height)
        # la barra delle voci, alta 26, è stirata sull'altezza della voce (nono argomento di 0x001f6ba0, [Verificato])
        if width == 256:
            blit(html, "bmp_skin_buttmisc", (256, top, 256, tall), x, y, 256, height)
        else:  # sinistra, centro ripetuto, destra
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
    """[Letto] 0x001375f0 (`img_tmsg_map`): lista della vista della mappa (0x002f9620) a +0x64..+0x68, voci da 0x34 byte con lo
    stesso schema dei messaggi di battaglia (+4 testo, +8 colore -> carattere con 0x00136c60, +0x1c/+0x20 posizione, +0x2c
    trasparenza); disegnate con 0x002296e8 (x = centro del testo)."""
    for entry in battle.vector(server, 0x2F9620 + 0x64, 0x34):
        string, colour = struct.unpack_from("<Ii", entry, 4)
        x, y, alpha = struct.unpack_from("<2i", entry, 0x1C) + struct.unpack_from("<i", entry, 0x2C)
        font = battle.MESSAGE_FONTS[colour if 0 <= colour < len(battle.MESSAGE_FONTS) else 6]
        battle.text(html, battle.wide_string(server, string), x, y, "center", font, alpha / 255)


def game_help(server, html, *_):
    """[Letto] 0x00119858 (`img_help_gm`, dati `GameMenu` 0x002f9098): riquadro di aiuto della battaglia, visibile se +0x9c (col pad
    +0x114) è acceso e il testo a +0xe4 non è vuoto; rettangolo a +0xa4 (x, y, larghezza, altezza a 16 bit), stato a +0xa0. [Verificato]
    solo per l'aiuto di un incantesimo (stato 10..29, cattura `hg2`): fondo e bordo come `help_box`, titolo (+0xe4, `font_system_dark`)
    centrato a y+2, poi le righe non vuote +0xec, +0xf0, +0xf4, +0xf8, +0xfc, +0x100 (`font_small`) centrate (nella cattura appaiono centrate: [Ipotesi] il ramo con +0x24 diverso da 1 di `FUN_0021b470`), la prima a y+0x20,
    le altre ogni 26. Gli stati 0/1 (elenco delle sette abilità) e 2..9 (altri aiuti) non sono ricostruiti."""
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
    """[Letto] 0x001376e0 (fine): con la vista (0x002f9620) +0xb0 accesa, intorno al nodo dell'eroe una freccia
    (`bmp_skin_battlemisc` 480,0 32x32, ruotata di -angolo) per ogni angolo (float) del vettore +0xb4..+0xb8, a distanza
    r = contatore/2 + 40 (contatore a 0x002f5614: +2 a ogni disegno, da 0 a 66): x = r·sin, y = -r·cos (angolo = direzione dal nord, in senso orario), meno 12 pixel."""
    import math
    from map_draw import MAP_VIEW, features, HERO, CITY, MAP_MANAGER
    if not server.read(MAP_VIEW + 0xB0, 1)[0]:
        return
    begin, end = struct.unpack("<2I", server.read(MAP_VIEW + 0xB4, 8))
    scroll_x, scroll_y = struct.unpack("<2i", server.read(MAP_VIEW + 0x4C, 8))
    manager = server.word(MAP_MANAGER)
    if end <= begin:
        return
    # [Ipotesi] il nodo è la città dove si trova l'eroe (verificato con Bartonia); altrove, la posizione dell'eroe.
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
    source = tuple(int(entry[k]) for k in ("x", "y", "width", "height"))
    # fondo e regole dei minigiochi tengono lo stesso nome di bitmap, ma il programma vi carica file diversi
    chosen_by_program = entry["bitmap"] in ("bmp_skin_backdrop", "bmp_rules")
    try:
        if chosen_by_program:
            raise FileNotFoundError
        url, total_w, total_h = picture(entry["bitmap"])
    except FileNotFoundError:
        # bitmap il cui file è scelto dal programma: grafica +0x14, bitmap +0x14, texture con il percorso a +8
        texture = server.word(server.word(server.word(address + 0x14) + 0x14))
        path = battle.wide_string(server, texture + 8)
        url, (total_w, total_h) = asset_picture(path if path.lower().endswith(".png") else path + ".png")
        scale = 2 if source[0] + source[2] > total_w or source[1] + source[3] > total_h else 1  # salvata a metà
        stretched(html, url, source, (total_w * scale, total_h * scale), x, y, width, height)
        return
    stretched(html, url, source, (total_w, total_h), x, y, width, height)


def wrap(value, font, width):
    """Le righe di un testo in una casella: va a capo sugli spazi quando la riga supera la larghezza."""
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
    """[Letto] 0x0022a068: flag 4 centrato, 2 a destra; 0x10 centrato in verticale, 0x20 in basso; senza il flag 0x800
    va a capo nella larghezza e tiene al più le righe che stanno nell'altezza (almeno una, al più 32)."""
    if not font_address or not value:
        return
    font = battle.wide_string(server, server.word(font_address))
    if font not in battle.fonts():
        return
    align = "center" if flags & 4 else "right" if flags & 2 else "left"
    anchor = x + {"left": 0, "center": width // 2, "right": width}[align]
    height = max(struct.unpack("<h", server.read(server.word(font_address + 0x10) + 6, 2))[0], 1)  # altezza di riga
    lines = [value] if flags & 0x800 else wrap(value, font, width)[:max(min(tall // height, 32), 1)]
    if flags & 0x10:
        y += tall // 2 - (height * len(lines) >> 1)
    elif flags & 0x20:
        y += tall - ((height * len(lines) >> 1) + 1)
    for i, line in enumerate(lines):
        if line:
            battle.text(html, line, anchor, y + i * height, align, font)


def edit_box(server, html, missing, address, x, y, width, height):
    """[Letto] 0x002285a8 (cEditor): sfondo +0x64; col pad, se +0x5c non è vuoto, l'icona del pulsante +0x294 (misure
    +0x298..+0x29e) sposta il testo di +0x29c. Il testo è nel buffer a +0x88, nel carattere di +0x80, con margini
    +0x78/+0x7a e opzioni +0x84. Il cursore lampeggiante (+0x2a0) non è disegnato."""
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
        # cursore: copre l'ultimo carattere (almeno 8 pixel); lampeggia, qui lo si mostra sempre
        kept = text_[:max(half(0x7C), 0) or len(text_)]
        before = battle.measure(kept[:-1], font) if kept[:-1] else 0
        graphic(server, html, missing, server.word(address + 0x2A0), x + margin_x + before, y,
                max(battle.measure(kept, font) - before, 8), height)
    label(server, html, server.word(address + 0x80), text_, x + margin_x,
          y + margin_y, width - 2 * margin_x, server.word(address + 0x84), height - 2 * margin_y)


def drop_list(server, html, missing, address, x, y, width, height, gamepad=False):
    """[Letto] 0x00227868 (cDropList): grafica per stato (+0x6c), voce scelta (+0x92) centrata in altezza; aperta
    (stato 2): testa, voci alte +0xf8 (+0x90 quella indicata) e fondo. +0x98 i testi, +0xfc/+0xfe i margini."""
    half = lambda offset: struct.unpack("<h", server.read(address + offset, 2))[0]
    state, enabled = half(6), server.read(address + 1, 1)[0]
    base = 0x78 if not enabled else 0x6C + 4 * state if 0 <= state <= 2 else None
    if base:
        graphic(server, html, missing, server.word(address + base), x, y, width, height)
    left, margin = half(0xFC), half(0xFE)
    item = lambda index: battle.wide_string(server, server.word(address + 0x98 + 4 * index))
    shift = 0
    if gamepad:  # cGamepadDropList ([Letto] 0x0021ee30): icona del pulsante a +0x114, il resto si sposta di +0x11c
        if enabled:
            graphic(server, html, missing, server.word(address + 0x114), x + half(0x118), y + half(0x11A),
                    half(0x11C), half(0x11E))
        shift = half(0x118) + half(0x11C)

    def row(font, index, top, tall, flags=0x810):
        label(server, html, server.word(address + font), item(index), x + shift + left, top,
              width - 2 * left, flags, tall)

    if half(0x92) >= 0:
        if gamepad:  # [Letto] flag 0x801: allineato in alto, a +0xfe dal bordo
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
    elif kind == DOUBLE_TEXT_BUTTON:  # [Letto] cDoubleTextButton 0x00234738: come un pulsante, più due testi (+0x24 e +0x94)
        if 0 <= state <= 3:
            graphic(server, html, missing, word(0x6C + 4 * state), x, y, width, height)
        for text_pointer, font, dx, dy in ((0x24, 0x84, 0x98, 0x9A), (0x94, 0x90, 0x9C, 0x9E)):
            if word(text_pointer):
                label(server, html, word(font), battle.wide_string(server, word(text_pointer)), x + half(dx),
                      y + half(dy) + 1 + (state == 2), width, 9, height)
    elif kind == CHECK_BOX:  # [Letto] 0x00225708: grafiche per stato (spenta o accesa), testo dopo la casella
        base = 0x94 if word(0x34) else 0x6C
        if 0 <= state <= 3:
            graphic(server, html, missing, word(base + 4 * state), x, y, half(0x90), height)
        indent = half(0x90) + 4
        label(server, html, word(0x84), value, x + indent, y + half(0x8C), width - indent, word(0x88), height)
    elif kind == VERTICAL_SCROLLBAR:  # [Letto] 0x002323c8: binario, frecce e cursore quadrato (+0x98 di lato)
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
    """Una copia dei 32 MB della memoria EE, con le stesse letture di `DebugServer`."""

    def __init__(self, path):
        self.data = Path(path).read_bytes()

    def read(self, address, length):
        return self.data[address:address + length]

    def word(self, address):
        return struct.unpack_from("<I", self.data, address)[0]


def watch():
    """Salva la memoria ogni volta che la lista dell'eroe mostra una pagina non ancora vista."""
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
                continue  # pagina cambiata durante la copia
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
