"""Genera da analysis/classes.json l'elenco dei simboli da applicare in Ghidra.

Colonne TSV: tipo, indirizzo, classe, nome, commento. Solo i nomi di classe sono originali.
"""
import argparse
import json
import re
from pathlib import Path


def class_name(mangled):
    """Toglie il prefisso di lunghezza ai nomi semplici; gli altri restano in forma mangled."""
    match = re.fullmatch(r"(\d+)([A-Za-z_]\w*)", mangled)
    return match[2] if match and int(match[1]) == len(match[2]) else mangled


def methods(record):
    return record["vtables"][0]["methods"] if record["vtables"] else []


def introducer(classes, node, slot):
    """Classe più alta della catena che ha lo stesso puntatore nello stesso slot."""
    pointer = methods(classes[node])[slot]
    found, current = node, classes[node]["base"]
    while current in classes:
        inherited = methods(classes[current])
        if inherited:
            if slot >= len(inherited) or inherited[slot] != pointer:
                break
            found = current
        current = classes[current]["base"]
    return found


def symbols(classes):
    rows, uses = [], {}
    for node, record in classes.items():
        name = class_name(record["name"])
        for vtable in record["vtables"]:
            rows.append(("label", vtable["address"], name, "vtable",
                         f"[Ricostruito] vtable di {name} (nome di classe originale da RTTI)"))
        for function in record["typeinfo_functions"]:
            # La stessa funzione registra anche le basi: conta solo la classe propria.
            rows.append(("function", function, name, "typeinfo_fn",
                         f"[Ricostruito] funzione typeinfo di {name}"))
        for slot, pointer in enumerate(methods(record)):
            # Indice nella vtable: la voce 0 è quella di typeinfo.
            uses.setdefault(pointer, set()).add((introducer(classes, node, slot), slot + 1))
    for pointer, owners in uses.items():
        listed = sorted((class_name(classes[node]["name"]), index) for node, index in owners)
        if len(listed) == 1:
            name, index = listed[0]
            rows.append(("function", pointer, name, f"vf{index:02d}",
                         f"[Ricostruito] metodo virtuale, voce {index} della vtable, introdotto in {name}"))
        else:
            text = ", ".join(f"{name}[{index}]" for name, index in listed[:12])
            rows.append(("comment", pointer, "", "",
                         f"[Ricostruito] condivisa tra {len(listed)} voci di vtable: {text}"))
    return sorted(rows, key=lambda row: (row[1], row[0]))


def main():
    parser = argparse.ArgumentParser(description=__doc__)
    parser.add_argument("classes")
    parser.add_argument("output")
    args = parser.parse_args()
    raw = json.loads(Path(args.classes).read_text())
    rows = symbols({int(key, 16): value for key, value in raw.items()})
    Path(args.output).write_text(
        "".join(f"{kind}\t{address:08x}\t{owner}\t{name}\t{comment}\n"
                for kind, address, owner, name, comment in rows), encoding="utf-8")
    for kind in ("label", "function", "comment"):
        print(kind, sum(row[0] == kind for row in rows))
    functions = [row[1] for row in rows if row[0] == "function"]
    print("indirizzi funzione duplicati", len(functions) - len(set(functions)))


if __name__ == "__main__":
    main()
