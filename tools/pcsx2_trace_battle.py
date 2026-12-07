#!/usr/bin/env python3
"""Registra una battaglia intera, mossa per mossa, per tests/replay_battle.cpp.

Prima di ogni mossa (tua o del mostro) scrive lo stato completo; la mossa successiva è il risultato della precedente.
  MOSSA swap x1 y1 x2 y2        (0x001a8dd8, prima dello scambio)
  MOSSA cast giocatore CODICE   (0x001658f8, prima del tiro di resistenza e del costo)
  MOSSA end                     (0x00164e30, fine della battaglia)
  T posizione round extra finita n ordine[n] saltati[n]
  G celle[72] indicatori[8]     (griglia per colonne; indicatori +0x384..+0x38b)
  D g|c|s prossimo rimasti stato (esadecimale, 624 parole): dadi delle gemme, del turno extra e degli script
  P giocatore chiave valori...  (un valore per riga di chiave)
  .
Dopo la mossa possono seguire:
  X valore_a_16_bit             tiro di resistenza (dado generale)
  INPUT a b                     bersaglio dell'incantesimo (0x002f9120), all'esecuzione di CastSpell
  D s ...                       dado degli script all'esecuzione (sostituisce quello della mossa)
Richiede PCSX2 con DebugServer (docs/TOOLS.md). Solo SLES-54995.
"""
import argparse
import struct
import time

from pcsx2_trace_board import raw_value, registers
from pcsx2_trace_effects import (GRID, ITEM_TABLE, MANAGER_GP_OFFSET, PLAYERS, SPELL_MANAGER,
                                 SYNC_DICE_GP_OFFSET, code_name)
from pcsx2_watch_gold import DebugServer

SWAP, RESIST, END, EXECUTE = 0x001A8DD8, 0x001658F8, 0x00164E30, 0x001A07E8
RESIST_ROLL = 0x00165994  # ritorno del tiro dentro 0x001658f8
TURNS = 0x002F5D78
INPUTS = 0x002F9120
GENERAL_DICE = 0x0034DE40
GP = 0x002FD2F0


def ints(server, address, count):
    return list(struct.unpack(f"<{count}i", server.read(address, count * 4))) if count else []


def vector(server, address):
    begin, end = struct.unpack("<2I", server.read(address, 8))
    return ints(server, begin, (end - begin) // 4) if end > begin else []


def codes_list(server, character, offset, stride):
    first, last = server.word(character + offset), server.word(character + offset + 4)
    if not 0 < last - first < stride * 200:
        return []
    return [code_name(server.word(entry)) for entry in range(first, last, stride)]


def character_code(server, character, control):
    """Come GET_CHARACTER_ID (0x001be8f8)."""
    value = server.word(character + 0x1A8) if control else server.word(character)
    return code_name(value) if value else "-"


def dice_line(server, name, dice):
    state = server.word(dice + 8)
    words = server.read(state, 624 * 4)
    next_pointer, left = server.word(state + 0x9C0), server.word(state + 0x9C4)
    index = (next_pointer - state) // 4 if next_pointer else 0
    return f"D {name} {index} {left} {words.hex()}"


def snapshot(server):
    turns = server.word(TURNS)
    players = server.word(PLAYERS)
    first, last = server.word(players), server.word(players + 4)
    count = (last - first) // 0xA8
    order, missed = ints(server, turns, count), ints(server, turns + 0x10, count)  # array in linea
    flags = server.read(turns + 0x2C, 3)
    lines = [" ".join(map(str, ["T", server.word(turns + 0x24), server.word(turns + 0x28), flags[2], flags[1], count,
                                *order, *missed]))]

    grid = server.word(GRID)
    cells = server.read(grid, 0x240)
    board = [struct.unpack_from("<i", cells, x * 0x48 + y * 8)[0] for x in range(8) for y in range(9)]
    lines.append(" ".join(map(str, ["G", *board, *server.read(grid + 0x384, 8)])))
    lines.append(dice_line(server, "g", grid + 0x38C))
    lines.append(dice_line(server, "c", grid + 0x39C))
    lines.append(dice_line(server, "s", server.word(GP + SYNC_DICE_GP_OFFSET) + 4))

    manager = server.word(GP + MANAGER_GP_OFFSET)
    definitions = server.word(manager)
    spell_table = server.word(server.word(SPELL_MANAGER))
    item_table = server.word(server.word(ITEM_TABLE))
    for index, record in enumerate(range(first, last, 0xA8)):
        data = server.read(record, 0xA8)
        word = lambda offset: struct.unpack_from("<i", data, offset)[0]
        character = word(0)
        control = data[0x10]

        def put(key, *values):
            lines.append(" ".join(map(str, ["P", index, key, *values])))

        put("code", character_code(server, character, control))
        put("control", control, data[0x11], data[0x12], word(0xC), data[0x14])
        # +0x50 vita massima, livello, esperienza, vita, mana[4], massimo[4], oro
        put("stats", *ints(server, character + 0x50, 13))
        put("skills", *ints(server, character + 0x34, 7))
        put("bonus", *[word(0x68 + k * 4) for k in range(7)])
        put("resistance", *[word(0x84 + k * 4) for k in range(4)], *[word(0x94 + k * 4) for k in range(4)],
            *ints(server, character + 0x98, 4))
        put("items", *[code_name(server.word(item_table + slot * 0x28)) if slot >= 0 else "-"
                       for slot in ints(server, character + 0x88, 4)])
        effects = []
        for entry in range(word(0x58), word(0x5C), 8):
            definition, duration = ints(server, entry, 2)
            effects.append(f"{code_name(server.word(definitions + definition * 0x24))}:{duration}")
        put("effects", *effects)
        spells = [code_name(server.word(spell_table + spell * 0x30)) for spell in vector(server, record + 0x28)]
        put("spells", *spells)
        put("cooldown_base", *vector(server, record + 0x38))
        put("cooldown", *vector(server, record + 0x48))
        put("learned", *(codes_list(server, character, 0xD0, 12) if control else []))
    lines.append(".")
    return lines


def main():
    parser = argparse.ArgumentParser(description=__doc__)
    parser.add_argument("--minutes", type=float, default=30)
    parser.add_argument("--log", required=True)
    args = parser.parse_args()

    server = DebugServer()
    sites = (SWAP, RESIST, END, EXECUTE, RESIST_ROLL)
    for address in sites:
        server.call("set_breakpoint", address=address)
    moves = 0
    deadline = time.monotonic() + args.minutes * 60
    try:
        with open(args.log, "w", encoding="ascii") as out:
            while time.monotonic() < deadline:
                status = server.call("status")["data"]
                pc = int(status["pc"], 16)
                if not status["paused"] or pc not in sites:
                    time.sleep(0.01)
                    continue
                values = registers(server)
                if pc == RESIST_ROLL:
                    lines = [f"X {raw_value(server, GENERAL_DICE)}"]
                elif pc == EXECUTE:
                    # Il dado degli script è riseminato dopo il controllo di resistenza: vale quello di adesso.
                    lines = [" ".join(map(str, ["INPUT", *ints(server, INPUTS, 2)])),
                             dice_line(server, "s", server.word(GP + SYNC_DICE_GP_OFFSET) + 4)]
                else:
                    if pc == SWAP:
                        head = ["MOSSA", "swap", *[values[r] for r in ("a1", "a2", "a3", "t0")]]
                    elif pc == RESIST:
                        table = server.word(server.word(SPELL_MANAGER))
                        head = ["MOSSA", "cast", values["a1"], code_name(server.word(table + values["a2"] * 0x30))]
                    else:
                        head = ["MOSSA", "end"]
                    lines = [" ".join(map(str, head)), *snapshot(server)]
                    moves += 1
                    print(f"{moves}: {' '.join(map(str, head))}", flush=True)
                out.write("\n".join(lines) + "\n")
                out.flush()
                server.call("resume")
                if pc == END:  # battaglia finita: si tolgono i punti di arresto
                    break
    finally:
        for address in sites:
            server.call("remove_breakpoint", address=address)
        print(f"mosse registrate: {moves}")


if __name__ == "__main__":
    main()
