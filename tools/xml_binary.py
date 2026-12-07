"""Lettore dei file `.xml` binari del gioco (formato in docs/FORMATS.md; caricatore 0x001f2dd0, rilocazione 0x002a8958).

Uso: py -3.11 tools/xml_binary.py FILE        stampa il documento come XML testuale
     py -3.11 tools/xml_binary.py --check DIR legge tutti i .xml e riassume
"""
import struct
import sys
from pathlib import Path
from xml.sax.saxutils import escape, quoteattr

ATTRIBUTE, ELEMENT, TEXT = 1, 2, 3


def load(path):
    """Restituisce (documento, byte dei nodi usati, byte dei nodi, byte oltre i dati); None se il file è vuoto."""
    raw = Path(path).read_bytes()
    if len(raw) < 8:
        return None
    strings_at, size = struct.unpack_from("<2I", raw, 0)
    data = raw[8:8 + size]
    if len(data) != size or strings_at > size:
        raise ValueError("lunghezze incoerenti")

    def string(offset):
        end = strings_at + offset
        while data[end:end + 2] != b"\0\0":
            if end + 2 > size:
                raise ValueError("stringa fuori dai dati")
            end += 2
        return data[strings_at + offset:end].decode("utf-16-le")

    def element(at):
        name, count = struct.unpack_from("<2I", data, at)
        node = {"name": string(name), "attributes": [], "children": []}
        table = at + 0x18
        cursor = table + count * 8
        for index in range(count):
            kind = struct.unpack_from("<I", data, table + index * 8)[0]
            if kind == ATTRIBUTE:
                key, value = struct.unpack_from("<2I", data, cursor)
                node["attributes"].append((string(key), string(value)))
                cursor += 8
            elif kind == ELEMENT:
                child, cursor = element(cursor)
                node["children"].append(child)
            elif kind == TEXT:
                node["children"].append(string(struct.unpack_from("<I", data, cursor)[0]))
                cursor += 4
            elif kind != 0:
                raise ValueError(f"tipo di figlio sconosciuto {kind}")
        return node, cursor

    document, used = element(0)
    return document, used, strings_at, len(raw) - 8 - size


def to_text(node, depth=0):
    pad = "  " * depth
    attributes = "".join(f" {key}={quoteattr(value)}" for key, value in node["attributes"])
    if not node["children"]:
        return f"{pad}<{node['name']}{attributes}/>"
    if all(isinstance(child, str) for child in node["children"]):
        return f"{pad}<{node['name']}{attributes}>{escape(''.join(node['children']))}</{node['name']}>"
    inner = "\n".join(to_text(c, depth + 1) if isinstance(c, dict) else pad + "  " + escape(c) for c in node["children"])
    return f"{pad}<{node['name']}{attributes}>\n{inner}\n{pad}</{node['name']}>"


def main():
    sys.stdout.reconfigure(encoding="utf-8")
    if sys.argv[1] == "--check":
        good = empty = exact = 0
        extra, bad = [], []
        for path in sorted(Path(sys.argv[2]).rglob("*.xml")):
            try:
                result = load(path)
            except (ValueError, struct.error, UnicodeDecodeError) as error:
                bad.append(f"{path}: {error}")
                continue
            if result is None:
                empty += 1
                continue
            _, used, strings_at, tail = result
            good += 1
            exact += used == strings_at
            if tail:
                extra.append(tail)
        print(f"letti {good}, vuoti {empty}, errori {len(bad)}; nodi che finiscono dove iniziano le stringhe {exact}; "
              f"file con byte oltre i dati {len(extra)}")
        print("\n".join(bad[:10]))
        return
    result = load(sys.argv[1])
    if result:
        print("\n".join(to_text(child) for child in result[0]["children"] if isinstance(child, dict)))


if __name__ == "__main__":
    main()
