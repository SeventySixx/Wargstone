"""Decompila gli script con unluac (esterno) e controlla l'output contro il bytecode."""
import argparse
import hashlib
import re
import subprocess
from concurrent.futures import ThreadPoolExecutor
from pathlib import Path

from lua50_chunk import load

UNLUAC_SHA256 = "98be0fa84ac73ca66dce2842a2e4512226f4c611b6500dc96415571fc5538fcc"
STRING = re.compile(r'"((?:[^"\\\n]|\\.)*)"')
NUMBER = re.compile(r"(?<![\w.])\d+(?:\.\d+)?(?:[eE][+-]?\d+)?")


def check(chunk, text):
    """Restituisce le costanti del bytecode che non si ritrovano nel sorgente. È un controllo parziale."""
    literals = set(STRING.findall(text))
    words = set(re.findall(r"\w+", text))
    numbers = [float(n) for n in NUMBER.findall(STRING.sub('""', text))]
    missing = []
    for proto in chunk.walk():
        for value in proto.strings:
            plain = value in literals or value in words
            # Stringhe con caratteri speciali compaiono con sequenze di escape: si confrontano le parole.
            if not plain and not all(w in words or w in text for w in re.findall(r"[A-Za-z0-9_]+", value)):
                missing.append(repr(value))
        for value in proto.numbers:
            if not any(abs(abs(value) - n) <= max(abs(value), 1.0) * 1e-6 for n in numbers):
                missing.append(repr(value))
    return missing


def decompile(java, jar, source, target):
    chunk = load(source.read_bytes())
    result = subprocess.run([java, "-jar", jar, str(source)], capture_output=True, timeout=120)
    if result.returncode or not result.stdout:
        return source, "errore", result.stderr.decode("latin-1")[:200]
    target.parent.mkdir(parents=True, exist_ok=True)
    target.write_bytes(result.stdout)
    text = result.stdout.decode("latin-1")
    missing = check(chunk, text)
    if missing:
        return source, "costanti mancanti", ", ".join(missing[:5])
    if result.stderr or "unluac" in text.lower() or "decompiler error" in text.lower():
        return source, "avviso", (result.stderr.decode("latin-1") or "marcatore nel sorgente")[:200]
    return source, "ok", ""


def main():
    parser = argparse.ArgumentParser(description=__doc__)
    parser.add_argument("source")
    parser.add_argument("target")
    parser.add_argument("--java", default="<TOOLS_DIR>/jdk-25/bin/java.exe")
    parser.add_argument("--jar", default="<TOOLS_DIR>/unluac/unluac_2025_12_23.jar")
    args = parser.parse_args()
    if hashlib.sha256(Path(args.jar).read_bytes()).hexdigest() != UNLUAC_SHA256:
        raise SystemExit("unluac diverso dalla copia registrata")
    root = Path(args.source)
    scripts = sorted(p for p in root.rglob("*") if p.suffix.lower() == ".lua")
    with ThreadPoolExecutor(8) as pool:
        results = list(pool.map(
            lambda p: decompile(args.java, args.jar, p, Path(args.target, p.relative_to(root))), scripts))
    for source, status, detail in results:
        if status != "ok":
            print(status, source, detail)
    for status in sorted({r[1] for r in results}):
        print(status, sum(r[1] == status for r in results))
    protos = [p for s in scripts for p in load(s.read_bytes()).walk()]
    print("script", len(scripts), "funzioni", len(protos),
          "con righe", sum(p.lines > 0 for p in protos), "variabili locali", sum(len(p.locals) for p in protos))


if __name__ == "__main__":
    main()
