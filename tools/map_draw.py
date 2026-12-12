"""La mappa del mondo, letta dalla memoria del gioco: usata da menu_screen.py per le grafiche `img_campaign_map` e
`img_questpic`.

[Letto] Gestore della mappa *0x002f5b20: +0x3c lista degli elementi (nodo +0 successivo, +8 oggetto), +0x78 colonne,
+0x7c/+0x80 misure di una piastrella, +0x84..+0x88 piastrelle da 16 byte (riga, colonna, nome del file, texture).
Vista a 0x002f9620: +0x4c/+0x50 angolo in alto a sinistra, in punti mappa.
Elemento (`cFeature`): +6 visibile, +8 segnale di missione, +0xc/+0xe centro, +0x10/+0x12 angolo, +0x30 vtable.
"""
import functools
import struct
from pathlib import Path

import battle_screen as battle
from xml_binary import load

MAP_MANAGER, MAP_VIEW = 0x2F5B20, 0x2F9620
DEST_W, DEST_H = 102, 130  # [Ipotesi] misurati sulla cattura `nd1` (sorgente 85x106)
CITY, ENCOUNTER, HERO, ROAD, RUIN, WAYPOINT = 0x2CAA90, 0x2CAAD0, 0x2CAB10, 0x2CAB50, 0x2CAB90, 0x2CABD0


@functools.cache
def asset_picture(path):
    """Il PNG estratto di un file del gioco (la versione ps2, se c'è) e le sue misure logiche."""
    folder, _, name = path.replace(chr(92), "/").rpartition("/")
    full, console = Path(f"analysis/png/{folder}/{name}.png"), Path(f"analysis/png/{folder}/ps2/{name}.png")
    used = console if console.exists() else full
    size = battle.png_size(full if full.exists() else used)
    return "../" + used.as_posix().removeprefix("analysis/"), size


def piece(html, path, source, x, y, width=None, height=None):
    """Il ritaglio (x, y, larghezza, altezza) di un'immagine, disegnato in (x, y)."""
    url, (total_w, total_h) = asset_picture(path)
    sx, sy, sw, sh = source
    width, height = width or sw, height or sh
    fx, fy = width / sw, height / sh
    html.append(f"<div style='position:absolute;left:{x}px;top:{y}px;width:{width}px;height:{height}px;"
                f"background:url(\"{url}\") -{sx * fx}px -{sy * fy}px/{total_w * fx}px {total_h * fy}px'></div>")


@functools.cache
def all_texts():
    """Tutte le chiavi di testo italiane, di tutti i file."""
    texts = {}
    root = Path("analysis/pak/Italian")
    for file in sorted(root.rglob("*.xml")):  # comprese le sottocartelle (ps2/PlatformText.xml)
        tree = load(str(file))
        for node in battle.elements(tree[0], "Text") if tree else ():
            if "tag" in node:
                texts.setdefault(node["tag"], file.relative_to(root).with_suffix("").as_posix())
    return texts


def translate(key):
    name = all_texts().get(key)
    return battle.italian(key, name) if name else key


def line_width(value, font):
    table_, _ = battle.glyphs(battle.fonts()[font]["file"].split(chr(92))[-1])
    return sum(table_.get(ord(c), table_[ord("?")])["trailing"] for c in value)


def features(server, manager):
    head = server.word(manager + 0x3C)
    node = server.word(head)
    while node != head:
        yield server.word(node + 8)
        node = server.word(node)


def sprite_object(server, html, address, x, y, angle):
    """[Letto] 0x001dbbf8 e 0x001dc108: figura animata (+0 definizione con il file a +4, +4 animazione, +0xc tempo)."""
    definition, animation, time_ = (server.word(address + o) for o in (0, 4, 0xC))
    if not definition or not animation:
        return
    path = battle.wide_string(server, server.word(definition + 4))
    raw = server.read(animation, 0x30)
    directions = struct.unpack_from("<i", raw, 4)[0]
    sx, sy, step_x, step_y, width, height, anchor_x, anchor_y = struct.unpack_from("<8h", raw, 8)
    duration, first, last = struct.unpack_from("<3I", raw, 0x18)
    degrees = int(angle * 180 / 3.1415927) % 360
    turn = {2: (degrees + 90) // 180 % 2, 4: (degrees + 45) // 90 % 4, 8: (degrees + 22) // 45 % 8}.get(directions, 0)
    frames = [struct.unpack("<2i2hf", server.read(a, 16)) for a in range(first, last, 16)]
    chosen, total = frames[0], 0
    for frame in frames:
        total += frame[1]
        if duration and time_ % duration <= total:
            chosen = frame
            break
    index, _, off_x, off_y, scale = chosen
    column, row = (index, turn) if raw[0x2C] else (turn, index)
    grow_x, grow_y = width * scale - width, height * scale - height  # [Letto] 0x001dc108: troncati verso zero
    w, h = width + int(grow_x), height + int(grow_y)
    piece(html, path, (sx + column * step_x, sy + row * step_y, width, height),
          x + off_x - anchor_x - int(grow_x * 0.5), y + off_y - anchor_y - int(grow_y * 0.5), w, h)


def city(server, html, obj, raw, layer, cx, cy, manager, here):
    """[Letto] cFeatureCity::vf02 (0x001d9c50)."""
    state, flag = struct.unpack_from("<i", raw, 0x78)[0], raw[0x7C]
    variant, animation, bob = (struct.unpack_from("<i", raw, o)[0] for o in (0x84, 0x8C, 0x94))
    marker = struct.unpack_from("<i", raw, 8)[0]
    x, y, left, top = struct.unpack_from("<4h", raw, 0xC)
    sheet = "Assets\\Graphics\\Sites.png"
    if layer == 1:
        row = variant * 64 + 100
        if not flag:
            source = {1: (0, row), 2: (64, row), 3: (animation * 64 + 128, row), 4: (384, 100)}.get(state)
            if source:
                piece(html, sheet, (*source, 64, 64), left - cx, top - cy)
        elif state in (2, 3):
            piece(html, sheet, (0 if state == 2 else animation * 100 + 100, 0, 100, 100), left - cx, top - cy)
        offset = (20 if state in (2, 3) else 0) if flag else (12 if state in (1, 2, 3, 4) else 0)
        place_name(server, html, obj, x, y + offset + (12 if here else 0), cx, cy, manager, "font_quest_large")
    elif layer == 2 and marker:
        if flag:
            lift = bob - 80 if state in (2, 3) else 0
        else:
            lift = bob - 70 if state in (1, 2, 3, 4) else 0
        source = {1: (448, 100, 16, 32), 2: (468, 100, 16, 32), 3: (488, 100, 12, 24), 4: (468, 135, 16, 32),
                  5: (448, 135, 18, 28)}.get(marker)
        if source:
            piece(html, sheet, source, x - cx - 6, y - cy + lift)


def place_name(server, html, obj, x, y, cx, cy, manager, font):
    """Il nome (testo a +0x34 dell'elemento), centrato e tenuto ad almeno 60 punti dai bordi della mappa."""
    name = battle.wide_string(server, obj + 0x34)
    if not name:
        return
    half = line_width(name, font) // 2
    whole = server.word(manager + 0x78) * server.word(manager + 0x7C)
    if x - half < 60:
        x = half + 60
    elif whole - 60 < x + half:
        x = whole - (half + 60)
    battle.text(html, name, x - cx, y - cy, "center", font)


def roads(server, html, objects, cx, cy):
    """[Letto] cFeatureRoad::vf02 (0x001daf60): un segmento, con spessore e colore ARGB secondo lo stato (+0x48)."""
    html.append("<svg style='position:absolute;left:0;top:0;overflow:visible' width='1' height='1'>")
    for obj, raw, kind in objects:
        if kind != ROAD:
            continue
        x1, y1, x2, y2 = struct.unpack_from("<4h", raw, 0x40)
        state = struct.unpack_from("<i", raw, 0x48)[0]
        if state not in (0, 1, 2):
            continue
        width = struct.unpack("<f", server.read(0x2F645C + 4 * state, 4))[0]
        colour = server.word(0x2F6450 + 4 * state)
        alpha, rgb = min((colour >> 24) / 128, 1), colour & 0xFFFFFF  # per le linee 128 è pieno ([Verificato])
        width = max(width * 0.5, 1.6)  # [Ipotesi] il minimo è un pixel del GS (640 di larghezza), non un punto del gioco
        html.append(f"<line x1='{x1 - cx}' y1='{y1 - cy}' x2='{x2 - cx}' y2='{y2 - cy}' stroke='#{rgb:06x}' "
                    f"stroke-opacity='{alpha:.3f}' stroke-width='{width}'/>")
    html.append("</svg>")


def campaign_map(server, html, x, y, width, height):
    """[Letto] 0x001376e0: piastrelle, strade, elementi e segnali. Le frecce del viaggio (+0xb0) non sono disegnate."""
    manager = server.word(MAP_MANAGER)
    if not manager:
        return
    scroll_x, scroll_y = struct.unpack("<2i", server.read(MAP_VIEW + 0x4C, 8))
    cx, cy = scroll_x - x, scroll_y - y  # da punti mappa a punti schermo
    tile_w, tile_h = server.word(manager + 0x7C), server.word(manager + 0x80)
    html.append(f"<div style='position:absolute;left:0;top:0;width:1024px;height:768px;clip-path:inset({y}px 0 "
                f"{max(768 - y - height, 0)}px 0)'>")
    for address in range(server.word(manager + 0x84), server.word(manager + 0x88), 16):
        row, column, name, _ = struct.unpack("<4I", server.read(address, 16))
        left, top = column * tile_w - cx, row * tile_h - cy
        if left < 1024 and left + tile_w > 0 and top < 768 and top + tile_h > 0:
            piece(html, battle.wide_string(server, name), (0, 0, tile_w, tile_h), left, top)
    objects = []
    for obj in features(server, manager):
        raw = server.read(obj, 0x100)
        if raw[6]:
            objects.append((obj, raw, struct.unpack_from("<I", raw, 0x30)[0]))
    roads(server, html, objects, cx, cy)
    location = server.word(current_hero(server) + 0x1B8)
    hovered = server.word(0x2F9680)  # il nodo indicato dal cursore
    cities = server.word(server.word(0x2F5998))  # tabella delle città, 0x480 byte l'una, codice in testa
    word = lambda raw, offset: struct.unpack_from("<I", raw, offset)[0]
    for layer in (1, 2):
        for obj, raw, kind in objects:
            x_, y_, left, top = struct.unpack_from("<4h", raw, 0xC)
            if kind == CITY:
                here = server.word(cities + word(raw, 0x74) * 0x480) == location
                city(server, html, obj, raw, layer, cx, cy, manager, here)
            elif layer != 1:
                continue
            elif kind == RUIN:  # [Letto] cFeatureRuin::vf02 (0x001db378)
                n = struct.unpack_from("<i", raw, 0x78)[0]
                piece(html, "Assets\\Graphics\\Sites.png", ((n % 4) * 128 + (64 if raw[0x7C] else 0),
                      (n // 4) * 64 + 228, 64, 64), left - cx, top - cy)
                place_name(server, html, obj, x_, y_ - 50, cx, cy, manager, "font_quest_medium")
            elif kind == WAYPOINT:  # [Letto] cFeatureWaypoint::vf02 (0x001db890): il nome solo se indicato
                look, frame = word(raw, 0x74), word(raw, 0x80)
                piece(html, "Assets\\Graphics\\Sites.png", (frame * 28 + look * 112, 484, 28, 28), left - cx,
                      top - cy)
                if hovered == obj:
                    place_name(server, html, obj, x_, y_ + 12, cx, cy, manager, "font_quest_small")
            elif kind == ENCOUNTER and word(raw, 0x34):  # cFeatureEncounter::vf02 (0x001da4b8)
                sprite_object(server, html, word(raw, 0x34), x_ - cx, y_ - cy, 3.1415927)
            elif kind == HERO:  # cFeatureHero::vf02 (0x001daac8): prima la cavalcatura (+0x44), poi l'eroe (+0x34)
                angle = struct.unpack_from("<f", raw, 0x3C)[0]
                for offset in (0x44, 0x34):
                    if word(raw, offset):
                        sprite_object(server, html, word(raw, offset), x_ - cx, y_ - cy, angle)
    html.append("</div>")


def current_hero(server, player=0):
    """[Letto] 0x001a1920 e 0x0016e5a0: la chiave in *0x002fa648 nella mappa del singleton 0x002f5ad0 (+4 testa; nodi:
    +8 sinistra, +0xc destra, +0x10 chiave, +0x14 personaggio)."""
    key = server.word(0x2FA648 + 4 * player)  # [Letto] 0x001a1920: chiave del giocatore `player` (0..4)
    node = server.word(server.word(server.word(0x2F5AD0) + 4) + 4)
    while node:
        other = server.word(node + 0x10)
        if other == key:
            return server.word(node + 0x14)
        node = server.word(node + (8 if key < other else 0xC))
    return 0


def node_picture(server, html, x, y):
    """[Letto] fine di 0x001366b0: con la vista +0x60 (nodo indicato) il ritaglio (indice%6·85, indice/6·106, 85x106) di
    `bmp_cities` (Cities.jpg 512x512) in (x-8, y-8). Indice: tipo 1 (città) `*0x002f5998 + n·0x480 + 0x450`, n a +0x74;
    tipo 2 `*0x002f5c60 + n·0x458 + 0x444`, n a +0x74; tipo 3 `*0x002f5d98 + n·0x458 + 0x450`, n a +0x78
    (n e il tipo sono letti dall'oggetto indicato, il suo primo campo)."""
    node = server.word(MAP_VIEW + 0x60)
    kind = server.word(node)
    if kind == 1:
        index = server.word(server.word(server.word(0x2F5998)) + server.word(node + 0x74) * 0x480 + 0x450)
    elif kind == 2:
        index = server.word(server.word(server.word(0x2F5C60)) + server.word(node + 0x74) * 0x458 + 0x444)
    elif kind == 3:
        index = server.word(server.word(server.word(0x2F5D98)) + server.word(node + 0x78) * 0x458 + 0x450)
    else:
        return
    if index >= 0x80000000:
        return
    piece(html, "Assets\\Graphics\\Cities.jpg", ((index % 6) * 85, (index // 6) * 106, 85, 106), x - 8, y - 8,
          DEST_W, DEST_H)


def quest_box(server, html, x, y, width, height):
    """[Letto] 0x001366b0: la data (già composta dal gioco in 0x002fa1b0) e le quattro righe delle missioni in corso
    (personaggio +0x1bc quante, +0x1c0 voci da 8 byte: missione, percentuale a +4). La figura mostrata al posto
    dell'elenco (vista +0x60) non è disegnata."""
    hero = current_hero(server)
    state = server.word(MAP_VIEW + 0xA0)
    if not hero:
        return
    if server.word(MAP_VIEW + 0x60) and state != 2:
        node_picture(server, html, x, y)
        return
    date = battle.wide_string(server, 0x2FA1B0)
    if line_width(date, "font_system_blue") >= 480 and "," in date:
        date = date.split(",", 1)[1].strip()
    battle.text(html, date, x + 250, y - 10, "center", "font_system_blue")
    count = server.word(hero + 0x1BC)
    manager = server.word(0x2F5C00)
    quests = range(server.word(manager + 8), server.word(manager + 0xC), 0x68)
    for row in range(4):
        top = y + row * 25 + 19
        if row >= count:
            battle.text(html, translate("[NOQUESTS0]") if row == 0 else "-", x + 29, top, "left", "font_system")
            continue
        wanted = server.word(hero + row * 8 + 0x1C0)
        quest = next((q for q in quests if server.word(q) == wanted), None)
        if quest is None:
            continue
        key = lambda offset: battle.wide_string(server, server.word(quest + offset)) if server.word(quest + offset) else ""
        title = translate(key(8))
        longer = f"{title}  ({translate(key(0x10))})" if key(0x10) else title
        if line_width(longer, "font_system") < 420 - 29:
            title = longer
        battle.text(html, title, x + 29, top, "left", "font_system")
        percent = struct.unpack("<H", server.read(hero + row * 8 + 0x1C4, 2))[0]
        battle.text(html, f"{percent}%", x + 420, top, "left", "font_system")
