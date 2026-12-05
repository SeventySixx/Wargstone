"""Documenta l'interfaccia tra motore (C++) e script Lua, incrociando tre fonti locali:

- stringhe di errore referenziate dalle funzioni C++ (tools/ghidra/ExportLuaStrings.java);
- chiamate e funzioni evento negli script decompilati (tools/decompile_lua.py);
- presenza dei nomi degli eventi nell'eseguibile.
"""
import argparse
import re
from collections import Counter, defaultdict
from pathlib import Path

STRING = re.compile(r'"(?:[^"\\\n]|\\.)*"')
CHECK = re.compile(r": arg (\d+) is not (?:an? )?(integer|string|floating point number)")
EVENT = re.compile(r"(?:function (On\w+)|\b(On\w+) = function)\s*\(([^)]*)\)")
TYPES = {"integer": "int", "string": "string", "floating point number": "float"}


def split_call(text, start):
    """Argomenti della chiamata la cui parentesi aperta è in `start` (stringhe già mascherate)."""
    depth, count, empty = 0, 1, True
    for position in range(start, len(text)):
        char = text[position]
        if char in "([{":
            depth += 1
        elif char in ")]}":
            depth -= 1
            if not depth:
                return 0 if empty else count
        elif char == "," and depth == 1:
            count += 1
        if depth >= 1 and position > start and not char.isspace():
            empty = False
    raise ValueError("parentesi non chiusa")


def find_calls(text, names):
    """Genera (nome, numero_argomenti, risultato_usato) per le chiamate alle funzioni note."""
    masked = STRING.sub('""', text)
    for match in re.finditer(r"(?<![\w.:])([A-Z][A-Z0-9_]+)\(", masked):
        if match[1] not in names:
            continue
        prefix = masked[masked.rfind("\n", 0, match.start()) + 1:match.start()]
        yield match[1], split_call(masked, match.end() - 1), bool(prefix.strip())


def read_checks(path):
    checks = defaultdict(dict)
    for line in Path(path).read_text(encoding="utf-8").splitlines():
        name, text = line.split("\t", 1)
        checks[name]  # registra anche le funzioni senza controlli
        match = CHECK.search(text)
        if match:
            checks[name].setdefault(int(match[1]), set()).add(TYPES[match[2]])
    return checks


def signature(arguments):
    return ", ".join(f"{i}:{'/'.join(sorted(arguments[i]))}" for i in sorted(arguments)) or "—"


def counts(counter):
    return ", ".join(f"{n} ({c})" for n, c in sorted(counter.items())) or "—"


def main():
    parser = argparse.ArgumentParser(description=__doc__)
    parser.add_argument("--checks", default="analysis/lua_strings.tsv")
    parser.add_argument("--scripts", default="analysis/lua_src")
    parser.add_argument("--elf", default="analysis/disc/SLES_549.95")
    parser.add_argument("--markdown", default="docs/SCRIPT_INTERFACE.md")
    args = parser.parse_args()
    checks = read_checks(args.checks)
    calls, used = defaultdict(Counter), Counter()
    events = defaultdict(lambda: {"params": Counter(), "folders": Counter()})
    root = Path(args.scripts)
    for path in sorted(p for p in root.rglob("*") if p.suffix.lower() == ".lua"):
        text = path.read_text(encoding="latin-1")
        for name, count, result in find_calls(text, checks):
            calls[name][count] += 1
            used[name] += result
        parts = path.relative_to(root).parts
        folder = parts[1] if len(parts) > 2 else parts[0]
        for match in EVENT.finditer(text):
            event = events[match[1] or match[2]]
            event["params"][match[3].strip()] += 1
            event["folders"][folder] += 1
    elf = Path(args.elf).read_bytes()

    mismatches = []
    rows = []
    for name in sorted(checks):
        highest = max(checks[name], default=0)
        if any(n != highest for n in calls[name]):
            mismatches.append(name)
        total = sum(calls[name].values())
        rows.append(f"| `{name}` | {signature(checks[name])} | {counts(calls[name])} | "
                    f"{f'{used[name]}/{total}' if total else '—'} |")
    lines = [
        "# Interfaccia motore - script", "",
        "Generato da `tools/script_interface.py`; non modificare a mano.", "",
        "## Funzioni C++ chiamate dagli script", "",
        "- **Controlli C++**: `posizione:tipo` ricavati dai messaggi di errore referenziati dalla funzione.",
        "  Non dimostrano che non esistano altri argomenti, né descrivono il valore restituito.",
        "- **Argomenti negli script**: `numero (chiamate)`, dal decompilato.",
        "- **Risultato usato**: chiamate non isolate su una riga (euristica testuale).", "",
        "| Funzione | Controlli C++ | Argomenti negli script | Risultato usato |", "|---|---|---|---|",
        *rows, "",
        "## Funzioni evento definite dagli script", "",
        "Nomi di funzioni e parametri provengono dalle informazioni di debug. La colonna «Nell'eseguibile»",
        "indica se il nome compare come stringa in `SLES_549.95`; non dimostra da dove venga chiamato.", "",
        "| Evento | Parametri (definizioni) | Cartelle | Nell'eseguibile |", "|---|---|---|---|",
    ]
    for name in sorted(events):
        event = events[name]
        params = "; ".join(f"`({p})` ×{c}" for p, c in event["params"].most_common())
        folders = ", ".join(f"{f} {c}" for f, c in event["folders"].most_common())
        present = "sì" if b"\0" + name.encode() + b"\0" in elf else "no"
        lines.append(f"| `{name}` | {params} | {folders} | {present} |")
    Path(args.markdown).write_text("\n".join(lines) + "\n", encoding="utf-8")

    print("funzioni", len(checks), "chiamate", sum(sum(c.values()) for c in calls.values()),
          "chiamate dagli script", sum(bool(calls[n]) for n in checks))
    print("controlli", sum(len(v) for v in checks.values()),
          "tipi ambigui", [n for n, v in checks.items() if any(len(t) > 1 for t in v.values())])
    print("buchi nelle posizioni", [n for n, v in checks.items() if v and sorted(v) != list(range(1, max(v) + 1))])
    print("discordanze", len(mismatches))
    for name in mismatches:
        print("   ", name, "C++:", signature(checks[name]), "| script:", counts(calls[name]))
    print("eventi", len(events), "assenti nell'eseguibile",
          [n for n in sorted(events) if b"\0" + n.encode() + b"\0" not in elf])
    print("eventi nell'eseguibile non definiti", sorted(
        {m.decode() for m in re.findall(rb"(?<=\0)On[A-Z][A-Za-z]+(?=\0)", elf)} - set(events)))


if __name__ == "__main__":
    main()
