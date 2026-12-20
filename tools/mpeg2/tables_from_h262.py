"""Writes decomp/Mpeg2Tables.inc from Annex B of ITU-T Rec. H.262 (the same text as ISO/IEC 13818-2).

    py -3.11 tools/mpeg2/tables_from_h262.py H262.pdf

The PDF of the recommendation (edition 02/2000 was used) is downloaded from itu.int and is not part of the repository.
Needs `pdftotext` (poppler; Git for Windows ships it). Every table is checked for its number of codes and for being
prefix-free.
"""
import re
import subprocess
import sys
from pathlib import Path

OUTPUT = Path(__file__).resolve().parents[2] / "decomp" / "Mpeg2Tables.inc"
END_OF_BLOCK, ESCAPE = 64, 65  # values of `a` that the decoder reads in the coefficient tables


def annex_b(pdf):
    text = subprocess.run(["pdftotext", "-raw", pdf, "-"], check=True, capture_output=True).stdout
    lines = [line.strip() for line in text.decode("latin-1").splitlines()]
    start = max(i for i, line in enumerate(lines) if line.endswith("Variable length code tables"))
    end = next(i for i in range(start, len(lines)) if lines[i].startswith("Annex C"))
    return lines[start:end]


def section(lines, first, last):
    """The lines from the caption of table `first` to the one that starts with `last`."""
    start = next(i for i, line in enumerate(lines) if line.startswith(f"Table {first} "))
    end = next(i for i in range(start + 1, len(lines)) if lines[i].startswith(last))
    return lines[start:end]


def address_increments(lines):
    """Table B.1: two columns, the values 1..17 on the left and 18..33 on the right."""
    codes = {}
    rows = [line for line in section(lines, "B.1", "B.2 Macroblock type") if re.match(r"[01]+ ", line)]
    for left, line in enumerate(rows, 1):
        right = left + 17
        tail = "macroblock_escape" if right > 33 else str(right)
        found = re.fullmatch(rf"([01 ]+?) {left} ([01 ]+?) {tail}", line)
        codes[left] = found[1].replace(" ", "")
        if right <= 33:
            codes[right] = found[2].replace(" ", "")
    return [(codes[value], value, 0) for value in sorted(codes)]


def macroblock_types(lines):
    """Tables B.2 to B.4: the code and six flags. Their rows follow a `Description` line, in the order of the tables."""
    row = re.compile(r"([01 ]+?) ([01]) ([01]) ([01]) ([01]) ([01]) ([01]) [A-Z].* \d")
    tables = []
    for i, line in enumerate(lines):
        if line != "Description" or len(tables) == 3:
            continue
        codes = []
        for following in lines[i + 1:]:
            found = row.fullmatch(following)
            if not found:
                break
            quant, forward, backward, pattern, intra = (int(found[n]) for n in range(2, 7))
            modes = intra * 1 + pattern * 2 + backward * 4 + forward * 8 + quant * 16  # as in Mpeg2.cpp
            codes.append((found[1].replace(" ", ""), modes, 0))
        tables.append(codes)
    return tables


def block_patterns(lines):
    """Table B.9: two columns of code and value."""
    codes = []
    for line in section(lines, "B.9", "NOTE"):
        words = line.replace(" (Note)", "").split()
        if len(words) < 4 or not re.fullmatch(r"[01]+", words[0]):
            continue
        # The codes of the right column all start with `0000` or `0001`.
        right = next(k for k in range(2, len(words)) if len(words[k]) == 4 and words[k].startswith("000"))
        codes.append(("".join(words[:right - 1]), int(words[right - 1]), 0))
        codes.append(("".join(words[right:-1]), int(words[-1]), 0))
    return codes


def motion_codes(lines):
    """Table B.10: the last bit of a code other than zero is the sign (0 positive), which the decoder reads apart."""
    positive, negative = {}, {}
    for line in section(lines, "B.10", "Table B.11"):
        found = re.fullmatch(r"([01][01 ]*?) (\D?)(\d+)", line)
        if found:
            (negative if found[2] else positive)[int(found[3])] = found[1].replace(" ", "")
    assert positive[0] == "1"
    for value, code in negative.items():
        assert positive[value] == code[:-1] + "0" and code[-1] == "1", value
    return [("1", 0, 0)] + [(positive[value][:-1], value, 0) for value in sorted(positive) if value]


def dc_sizes(lines, name):
    """Tables B.12 and B.13."""
    start = lines.index(f"Variable length code {name}") + 1
    codes = []
    for line in lines[start:]:
        found = re.fullmatch(r"([01][01 ]*?) (\d+)", line)
        if not found:
            break
        codes.append((found[1].replace(" ", ""), int(found[2]), 0))
    return codes


def coefficients(rows):
    """Tables B.14 and B.15: the sign `s` is read apart."""
    codes = []
    for line in rows:
        if found := re.fullmatch(r"([01][01 ]*?) \(Note 2\) End of Block", line):
            codes.append((found[1].replace(" ", ""), END_OF_BLOCK, 0))
        elif found := re.fullmatch(r"([01][01 ]*?) Escape", line):
            codes.append((found[1].replace(" ", ""), ESCAPE, 0))
        elif found := re.fullmatch(r"([01][01 ]*?) ?s (?:\(Note (\d)\) )?(\d+) (\d+)", line):
            if found[2] != "3":  # "1s", only for the first coefficient: built by the decoder
                codes.append((found[1].replace(" ", ""), int(found[3]), int(found[4])))
    return codes


def check(name, codes, count):
    assert len(codes) == count, f"{name}: {len(codes)} codes, expected {count}"
    words = sorted(code for code, _, _ in codes)
    assert not any(b.startswith(a) for a, b in zip(words, words[1:])), f"{name}: not prefix-free"
    assert len({(a, b) for _, a, b in codes}) == count, f"{name}: a value appears twice"


def main():
    lines = annex_b(sys.argv[1])
    types = macroblock_types(lines)
    tables = [  # name, codes, how many the table of the standard has
        ("kMba", address_increments(lines), 33),
        ("kMbI", types[0], 2),
        ("kMbP", types[1], 7),
        ("kMbB", types[2], 11),
        ("kCbp", block_patterns(lines), 64),
        ("kMotion", motion_codes(lines), 17),
        ("kDcLuma", dc_sizes(lines, "dct_dc_size_luminance"), 12),
        ("kDcChroma", dc_sizes(lines, "dct_dc_size_chrominance"), 12),
        # Table zero: 111 run/level pairs, end of block, escape. Table one is laid out around the caption of B.16.
        ("kDctB14", coefficients(section(lines, "B.14", "Table B.15")), 113),
        ("kDctB15", coefficients(section(lines, "B.15", "Fixed length code")), 113),
    ]
    out = [
        "// Variable length codes of ITU-T Rec. H.262 (2000) = ISO/IEC 13818-2, Annex B, one row per code:",
        "// {code bits (without the sign bit), value, value2}. Generated from the text of the recommendation by",
        "// `tools/mpeg2/tables_from_h262.py`: do not edit.",
    ]
    for name, codes, count in tables:
        check(name, codes, count)
        out.append(f"const Code {name}[] = {{")
        out += [f'    {{"{code}", {a}, {b}}},' for code, a, b in codes]
        out.append("};")
    OUTPUT.write_text("\n".join(out) + "\n", encoding="utf-8")
    print(f"written {OUTPUT}: {sum(count for _, _, count in tables)} codes")


if __name__ == "__main__":
    main()
