"""Extracts the C functions registered as Lua globals in SLES_549.95.

Pattern looked for (Lua 5.0): pushstring(L, name); pushcclosure(L, function, 0); settable(L, GLOBALS). The names of the
three supports are reconstructed by comparison with the Lua 5.0 API.
"""
import argparse
import hashlib
from pathlib import Path

from class_hierarchy import EXPECTED_SHA1, GP, LOAD_ADDRESS, LOAD_OFFSET, TEXT_SIZE, Image
from mips_calls import calls, words_of

PUSHSTRING, PUSHCCLOSURE, SETTABLE = 0x24ACC0, 0x24AE00, 0x24B198
GLOBALS_INDEX = (-10001) & 0xFFFFFFFF


def find_bindings(sequence):
    """From calls (start, address, destination, registers) derives (name_addr, function, upvalue, registrar)."""
    window = []
    for call in sequence:
        window = (window + [call])[-3:]
        if [c[2] for c in window] != [PUSHSTRING, PUSHCCLOSURE, SETTABLE]:
            continue
        push, closure, table = (c[3] for c in window)
        if table.get(5) == GLOBALS_INDEX and 5 in push and 5 in closure:
            yield push[5], closure[5], closure.get(6), window[0][0]


def main():
    parser = argparse.ArgumentParser(description=__doc__)
    parser.add_argument("elf")
    parser.add_argument("--symbols", required=True, help="TSV for ApplyClassSymbols.java")
    parser.add_argument("--markdown", required=True)
    args = parser.parse_args()
    data = Path(args.elf).read_bytes()
    if hashlib.sha1(data).hexdigest() != EXPECTED_SHA1:
        raise SystemExit("the executable differs from the analysed one")
    image = Image(data)
    sequence = list(calls(words_of(data[LOAD_OFFSET:LOAD_OFFSET + TEXT_SIZE]), LOAD_ADDRESS, GP))
    found = [(image.string(n), f, up, reg) for n, f, up, reg in find_bindings(sequence)]
    uses = {}
    for name, function, _, _ in found:
        uses.setdefault(function, []).append(name)

    rows = [f"function\t{address:08x}\t\t{label}\t[Reconstructed] {text}" for address, label, text in (
        (PUSHSTRING, "lua_pushstring", "Lua 5.0 API support"),
        (PUSHCCLOSURE, "lua_pushcclosure", "Lua 5.0 API support"),
        (SETTABLE, "lua_settable", "Lua 5.0 API support"))]
    for function, names in sorted(uses.items()):
        if len(names) == 1:
            rows.append(f"function\t{function:08x}\t\tluaapi_{names[0]}\t"
                        f"[Reconstructed] C function exposed to Lua with the original name {names[0]}")
        else:
            rows.append(f"comment\t{function:08x}\t\t\tExposed to Lua with several names: {', '.join(names)}")
    Path(args.symbols).write_text("\n".join(rows) + "\n", encoding="utf-8")

    lines = ["# Funzioni esposte a Lua", "",
             "Generato da `tools/lua_bindings.py`; non modificare a mano. I nomi Lua sono originali;",
             "l'indirizzo è quello della funzione C registrata. Il nome C++ di tali funzioni è ignoto.", "",
             "| Nome Lua | Indirizzo |", "|---|---|"]
    lines += [f"| `{name}` | `{function:#010x}` |" for name, function, _, _ in sorted(found)]
    Path(args.markdown).write_text("\n".join(lines) + "\n", encoding="utf-8")

    closures = [c for c in sequence if c[2] == PUSHCCLOSURE]
    print("registrations", len(found), "distinct names", len({f[0] for f in found}), "distinct functions", len(uses))
    print("calls to pushcclosure", len(closures))
    print("registrars", sorted({hex(f[3]) for f in found}), "upvalue", sorted({str(f[2]) for f in found}))
    print("names not in upper case", sorted(f[0] for f in found if not f[0].isupper()))
    print("shared", [v for v in uses.values() if len(v) > 1])
    print("calls outside the pattern", [hex(c[1]) for c in closures
                                    if c[3].get(5) not in uses])


if __name__ == "__main__":
    main()
