"""Suoni del gioco: ADPCM della PS2 (blocchi da 16 byte, 28 campioni, mono) dentro file chiamati `.wav` e `.ogg`.

[Letto] 0x001f0128: i suoni dei tipi 2..5 iniziano con frequenza (u32), 16/28 (float) e numero di blocchi (u32); la musica
(tipi 0 e 1) non ha intestazione ed è trasmessa a 44100 Hz. Registro: `Assets/ps2/Assets.xml`.

Uso: py -3.11 tools/audio.py                 converte tutto in analysis/audio/ (WAV PCM a 16 bit)
     py -3.11 tools/audio.py --catalogue     riscrive docs/SOUNDS.md
     py -3.11 tools/audio.py --check         confronta la decodifica con quella di ffmpeg
"""
import struct
import subprocess
import sys
import wave
from pathlib import Path

import xml_binary

PAK = Path("analysis/pak")
OUT = Path("analysis/audio")
MUSIC_RATE = 44100
FILTERS = ((0, 0), (60, 0), (115, -52), (98, -55), (122, -60))


def decode(blocks):
    """Campioni a 16 bit da blocchi PS-ADPCM. La predizione è troncata verso zero come in ffmpeg (`--check`: identici); il
    blocco con flag 7 è il terminatore e non contiene suono. [Da chiarire] l'arrotondamento dell'SPU2 (scarto inudibile)."""
    samples = []
    previous = before = 0
    for at in range(0, len(blocks) - 15, 16):
        if blocks[at + 1] == 7:
            continue
        shift, filter_ = blocks[at] & 0x0F, blocks[at] >> 4
        first, second = FILTERS[filter_]
        for byte in blocks[at + 2:at + 16]:
            for nibble in (byte & 0x0F, byte >> 4):
                value = ((nibble << 12) - ((nibble & 8) << 13)) >> shift
                value += int((previous * first + before * second) / 64)
                value = max(-32768, min(32767, value))
                samples.append(value)
                previous, before = value, previous
    return samples


def read(path):
    """(frequenza, blocchi ADPCM) di un file estratto da DATA.PAK."""
    data = Path(path).read_bytes()
    if Path(path).suffix.lower() == ".ogg":
        return MUSIC_RATE, data
    rate, ratio, count = struct.unpack_from("<IfI", data, 0)
    if abs(ratio - 16 / 28) > 1e-6 or 12 + count * 16 != len(data):
        raise ValueError(f"{path}: intestazione inattesa")
    return rate, data[12:]


def files():
    return sorted(p for p in PAK.rglob("*") if p.suffix.lower() in (".wav", ".ogg"))


def convert():
    for path in files():
        rate, blocks = read(path)
        samples = decode(blocks)
        target = OUT / path.relative_to(PAK).with_suffix(".wav")
        target.parent.mkdir(parents=True, exist_ok=True)
        with wave.open(str(target), "wb") as output:
            output.setnchannels(1)
            output.setsampwidth(2)
            output.setframerate(rate)
            output.writeframes(struct.pack(f"<{len(samples)}h", *samples))
    print("convertiti", len(files()), "file in", OUT.resolve())


def check():
    """Stessi blocchi dentro un'intestazione VAG, decodificati da ffmpeg: scarto massimo per file."""
    OUT.mkdir(parents=True, exist_ok=True)
    temporary = OUT / "check.vag"
    worst = 0
    for path in files():
        if path.stat().st_size > 200_000:  # bastano effetti e voci: la musica usa gli stessi blocchi
            continue
        rate, blocks = read(path)
        temporary.write_bytes(struct.pack(">4s4I12x16x", b"VAGp", 0x20, 0, len(blocks), rate) + blocks)
        raw = subprocess.run(["ffmpeg", "-v", "error", "-i", str(temporary), "-f", "s16le", "-"],
                             capture_output=True, check=True).stdout
        theirs = struct.unpack(f"<{len(raw) // 2}h", raw)
        ours = decode(blocks)
        kept = [at // 16 for at in range(0, len(blocks) - 15, 16) if blocks[at + 1] != 7]
        theirs = [sample for block in kept for sample in theirs[block * 28:block * 28 + 28]]
        difference = max((abs(a - b) for a, b in zip(ours, theirs)), default=0)
        worst = max(worst, difference)
        print(f"{path.name}: {len(ours)} campioni, ffmpeg {len(theirs)}, scarto massimo {difference}")
    temporary.unlink()
    print("scarto massimo complessivo", worst)


def walk(node):
    yield node
    for child in node["children"]:
        if isinstance(child, dict):
            yield from walk(child)


def registry():
    document = xml_binary.load(PAK / "Assets/ps2/Assets.xml")[0]
    for node in walk(document):
        if node["name"] == "Sound":
            yield dict(node["attributes"]), "".join(c for c in node["children"] if isinstance(c, str))


def catalogue():
    scripts = {path: path.read_text(encoding="utf-8", errors="ignore") for path in Path("analysis/lua_src").rglob("*.lua")}
    lines = ["# Suoni registrati", "",
             "Generato da `tools/audio.py --catalogue` da `Assets/ps2/Assets.xml`; non modificare a mano.",
             "«Script»: file Lua che nominano il suono. Durata calcolata dai blocchi ADPCM.", "",
             "| Nome | File | Tipo | Priorità | Hz | Secondi | Script |", "|---|---|---|---|---|---|---|"]
    for attributes, name in registry():
        path = PAK / name.replace("\\", "/")
        rate = seconds = "—"
        if path.exists():
            rate, blocks = read(path)
            seconds = f"{len(blocks) // 16 * 28 / rate:.2f}"
        users = sorted(p.stem for p, text in scripts.items() if f'"{attributes["tag"]}"' in text)
        lines.append(f"| `{attributes['tag']}` | `{name}` | {attributes['type']} | {attributes['priority']} | {rate} | "
                     f"{seconds} | {', '.join(users)} |")
    Path("docs/SOUNDS.md").write_text("\n".join(lines) + "\n", encoding="utf-8")
    print("scritto docs/SOUNDS.md:", len(lines) - 7, "voci")


if __name__ == "__main__":
    {"--check": check, "--catalogue": catalogue}.get(sys.argv[1] if len(sys.argv) > 1 else "", convert)()
