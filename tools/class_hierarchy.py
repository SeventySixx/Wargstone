"""Reconstructs hierarchy, vtables and virtual methods from the g++ 2.x RTTI of SLES_549.95.

The addresses of the RTTI supports apply only to this executable (docs/public/TECHNICAL_NOTES.md).
"""
import argparse
import hashlib
import json
import struct
from pathlib import Path

from mips_calls import calls, words_of

EXPECTED_SHA1 = "fd72dc5390935d0669512ff86dbab8ae4242a678"
GP = 0x2FD2F0
RTTI_SI = 0x23F518    # (node, name, base_node)
RTTI_USER = 0x23F538  # (node, name)
LOAD_ADDRESS, LOAD_OFFSET, FILE_SIZE = 0x100000, 0x1000, 0x1F7CC4
TEXT_SIZE = 0x1BD200
DATA_START, DATA_SIZE = 0x2C0180, 0x12020


class Image:
    def __init__(self, data):
        self.data = data

    def offset(self, address):
        return address - LOAD_ADDRESS + LOAD_OFFSET

    def word(self, address):
        return struct.unpack_from("<I", self.data, self.offset(address))[0]

    def string(self, address):
        start = self.offset(address)
        return self.data[start:self.data.index(b"\0", start)].decode("ascii")

    def is_code(self, address):
        return LOAD_ADDRESS <= address < LOAD_ADDRESS + TEXT_SIZE and address % 4 == 0


def read_classes(image):
    """Typeinfo node -> class. A function's own class is its last registration."""
    text = words_of(image.data[LOAD_OFFSET:LOAD_OFFSET + TEXT_SIZE])
    classes, own = {}, {}
    for start, _, target, regs in calls(text, LOAD_ADDRESS, GP):
        if target not in (RTTI_SI, RTTI_USER):
            continue
        node, name = regs[4], image.string(regs[5])
        base = regs[6] if target == RTTI_SI else None
        record = classes.setdefault(node, {"name": name, "base": base, "typeinfo_functions": []})
        if (record["name"], record["base"]) != (name, base):
            raise ValueError(f"inconsistent registrations for node {node:#x}")
        own[start] = node
    for function, node in own.items():
        classes[node]["typeinfo_functions"].append(function)
    return classes


def read_vtable(image, address):
    """Methods of a vtable: 8-byte entries {delta and index, pointer} after the typeinfo one."""
    methods = []
    cursor = address + 8
    while image.is_code(image.word(cursor + 4)):
        methods.append(image.word(cursor + 4))
        cursor += 8
    return methods


def find_vtables(image, classes):
    """The vtable starts with the entry {0, typeinfo function}: it is the value assigned to the vptr.

    Secondary vtables are not searched for (no registration with multiple bases identified).
    """
    owner = {f: node for node, c in classes.items() for f in c["typeinfo_functions"]}
    for record in classes.values():
        record["vtables"] = []
    for address in range(DATA_START, DATA_START + DATA_SIZE - 4, 4):
        function = image.word(address + 4)
        if function in owner and image.word(address) == 0:
            classes[owner[function]]["vtables"].append(
                {"address": address, "methods": read_vtable(image, address)})


def analyze(data):
    if hashlib.sha1(data).hexdigest() != EXPECTED_SHA1:
        raise ValueError("the executable differs from the analysed one")
    image = Image(data)
    classes = read_classes(image)
    find_vtables(image, classes)
    return classes


def methods_of(record):
    return record["vtables"][0]["methods"] if record["vtables"] else None


def render(classes):
    """Markdown tree: for every class vtable, number of entries, overridden and added."""
    children = {}
    for node, record in classes.items():
        base = record["base"] if record["base"] in classes else None
        children.setdefault(base, []).append(node)
    lines = []

    def visit(node, depth):
        record = classes[node]
        text = f"{'  ' * depth}- `{record['name']}`"
        own, base = methods_of(record), classes.get(record["base"])
        if own is not None:
            text += f" — vtable `{record['vtables'][0]['address']:#010x}`, {len(own)} voci"
            inherited = methods_of(base) if base else None
            if inherited is not None:
                changed = sum(a != b for a, b in zip(own, inherited))
                text += f", {changed} diverse dalla base, {max(len(own) - len(inherited), 0)} nuove"
        lines.append(text)
        for child in sorted(children.get(node, []), key=lambda n: classes[n]["name"]):
            visit(child, depth + 1)

    for root in sorted(children.get(None, []), key=lambda n: classes[n]["name"]):
        visit(root, 0)
    return "\n".join(lines)


def main():
    parser = argparse.ArgumentParser(description=__doc__)
    parser.add_argument("elf")
    parser.add_argument("--json", required=True)
    parser.add_argument("--markdown", required=True)
    args = parser.parse_args()
    classes = analyze(Path(args.elf).read_bytes())
    Path(args.json).write_text(json.dumps({f"{k:#x}": v for k, v in classes.items()}, indent=1))
    header = (
        "# Gerarchia delle classi\n\n"
        "Generato da `tools/class_hierarchy.py`; non modificare a mano. Nomi originali (RTTI, formato\n"
        "g++ v2 non demangled: il prefisso numerico è la lunghezza). Relazioni ricavate dalle chiamate\n"
        "di registrazione RTTI; conteggi delle vtable ricavati con un'euristica sul formato.\n"
        "Una classe senza vtable indicata non ne ha una individuata.\n\n")
    Path(args.markdown).write_text(header + render(classes) + "\n", encoding="utf-8")
    records = classes.values()
    print("classes", len(classes))
    print("with a base", sum(r["base"] is not None for r in records))
    print("unresolved base", sum(r["base"] is not None and r["base"] not in classes for r in records))
    print("vtables per class", {n: sum(len(r["vtables"]) == n for r in records) for n in range(4)})
    print("children with a vtable shorter than the base", [
        r["name"] for r in records
        if r["base"] in classes and methods_of(r) is not None and methods_of(classes[r["base"]]) is not None
        and len(methods_of(r)) < len(methods_of(classes[r["base"]]))])
    print("distinct methods", len({m for r in records for v in r["vtables"] for m in v["methods"]}))


if __name__ == "__main__":
    main()
