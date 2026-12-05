"""Stampa le stringhe ASCII di un file con il relativo offset (sola lettura)."""
import re
import sys

MIN_LENGTH = 4


def strings(data, min_length=MIN_LENGTH):
    for match in re.finditer(rb"[\x20-\x7e\t]{%d,}" % min_length, data):
        yield match.start(), match.group().decode("ascii")


if __name__ == "__main__":
    with open(sys.argv[1], "rb") as stream:
        for offset, text in strings(stream.read()):
            print(f"0x{offset:06x}\t{text}")
