"""Converte le immagini del gioco (nomi .png/.jpg, formato proprio) in PNG veri. Formato: docs/FORMATS.md.

Uso: ps2_texture.py CARTELLA_ORIGINE CARTELLA_DESTINAZIONE
"""
import struct
import sys
import zlib
from pathlib import Path


def unswizzle(data, width, height):
    """Riporta in ordine di riga i pixel a 8 bit disposti come nella memoria del GS."""
    out = bytearray(width * height)
    for y in range(height):
        block_row = (y & ~0xF) * width
        selector = (((y + 2) >> 2) & 1) * 4
        column_row = ((((y & ~3) >> 1) + (y & 1)) & 7) * width * 2
        for x in range(width):
            source = block_row + (x & ~0xF) * 2 + column_row + ((x + selector) & 7) * 4 + ((y >> 1) & 1) + ((x >> 2) & 2)
            out[y * width + x] = data[source]
    return bytes(out)


def read_texture(data):
    """Restituisce (larghezza, altezza, larghezza logica, altezza logica, pixel RGBA) oppure None."""
    if len(data) < 10 + 1024:
        return None
    width, height, logical_width, logical_height = struct.unpack("<4H", data[:8])
    if data[8:10] != b"\x01\x01" or len(data) != 10 + width * height + 1024:
        return None
    clut = data[10 + width * height:]
    palette = []
    for index in range(256):
        # Tavolozza PS2 (CSM1): i bit 3 e 4 dell'indice sono scambiati; l'alfa pieno vale 0x80.
        swapped = (index & ~0x18) | ((index & 0x08) << 1) | ((index & 0x10) >> 1)
        r, g, b, a = clut[swapped * 4:swapped * 4 + 4]
        palette.append(bytes((r, g, b, min(a * 2, 255))))
    indices = unswizzle(data[10:10 + width * height], width, height)
    pixels = b"".join(palette[p] for p in indices)
    return width, height, logical_width, logical_height, pixels


def write_png(path, width, height, rgba):
    def chunk(kind, body):
        return struct.pack(">I", len(body)) + kind + body + struct.pack(">I", zlib.crc32(kind + body))

    rows = b"".join(b"\0" + rgba[y * width * 4:(y + 1) * width * 4] for y in range(height))
    header = struct.pack(">IIBBBBB", width, height, 8, 6, 0, 0, 0)
    path.write_bytes(b"\x89PNG\r\n\x1a\n" + chunk(b"IHDR", header) + chunk(b"IDAT", zlib.compress(rows, 6))
                     + chunk(b"IEND", b""))


def main():
    source, target = Path(sys.argv[1]), Path(sys.argv[2])
    done = skipped = 0
    for path in sorted(source.rglob("*")):
        if path.suffix.lower() not in (".png", ".jpg", ".bmp", ".tga") or not path.is_file():
            continue
        texture = read_texture(path.read_bytes())
        if texture is None:
            skipped += 1
            continue
        out = target / path.relative_to(source)
        out = out.with_name(out.name + ".png")
        out.parent.mkdir(parents=True, exist_ok=True)
        write_png(out, texture[0], texture[1], texture[4])
        done += 1
    print("convertite", done, "non riconosciute", skipped)


if __name__ == "__main__":
    main()
