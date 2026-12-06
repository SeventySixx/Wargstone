"""Legge Assets/Runes/Runes.xml (XML binario del gioco, stringhe UTF-16LE) e stampa le tabelle.

Uso: py -3.11 tools/rune_data.py FILE_Runes.xml [FILE_RunesText.xml]
[Verificato] Dopo l'intestazione di 8 byte (u32 byte dei nodi, u32 byte delle stringhe) il blocco delle
stringhe inizia a 8 + primo u32 ed è una sequenza di stringhe terminate da zero: ogni elemento è il suo nome
seguito da coppie nome/valore dei suoi attributi (valore vuoto = stringa nulla). [Ipotesi] La struttura dei nodi
non è decodificata: i record si ricostruiscono dall'ordine delle stringhe.
"""
import struct
import sys

ELEMENTS = {"Base", "Power", "Modifier", "BaseModifier"}


def strings(data):
    start = 8 + struct.unpack_from("<I", data, 0)[0]
    text = data[start:].decode("utf-16le", errors="replace")
    return text.split("\0")


def records(data):
    tokens = strings(data)
    out, i = [], 0
    while i < len(tokens):
        if tokens[i] in ELEMENTS and i + 1 < len(tokens) and tokens[i + 1] in ("id", "base"):
            kind, fields = tokens[i], []
            i += 1
            while i + 1 < len(tokens) and tokens[i] not in ELEMENTS and tokens[i] != "":
                fields.append((tokens[i], tokens[i + 1]))
                i += 2
            out.append((kind, fields))
        else:
            i += 1
    return out


def main():
    data = open(sys.argv[1], "rb").read()
    for kind, fields in records(data):
        print(kind, " ".join(f"{k}={v}" for k, v in fields))


if __name__ == "__main__":
    main()
