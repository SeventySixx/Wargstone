#!/usr/bin/env python3
"""Records status effects, extra turns and board resolutions during a battle.

Writes the S lines of pcsx2_trace_board.py (read by tests/replay_board.cpp) and additional lines:
  EVENTO name arguments        turn, add, clear, duration, extra, swap, after_swap (entry of the functions)
  E player allowed life life_max mana[4] maximum[4] bonus[7] resistances[4] CODE:duration...
  F wildcard extra_turn multipliers   (board flags +0x384..+0x386)
  Y 16_bit_value result        roll of the script die (PERCENTILE_CHANCE_SYNC, GET_RANDOM_SYNC)
  C 16_bit_value result        roll of the board chance die (+0x39c): extra turn and random wildcards
  I player Llevel CODE...      level (+0x54) and equipped items (cCharacter +0x88, 4 indices) With --inject
  CODE:PLAYER:COPIES:AFTER_STEPS the game runs its own add-effect function (0x001647f0, duration of the definition) at
  the start of a resolution, after that number of steps: it serves to test effects that no source of the player applies.
  The rest of the state is restored. With --keep CODE:PLAYER the effect is reapplied (one copy) at the start of every
  resolution in which the player no longer has it: needed for effects that expire by themselves, like Hidden after the
  first hit taken. With --rune SLOT:CODE:AFTER_STEPS the code of the item equipped by the hero in position SLOT (0-3) is
  replaced in memory with that of a rune ('J' + base + modifier + power); at the end of the recording the original codes
  are restored (the memory card is not touched if you do not save). The following I lines show the rune. Requires PCSX2
  with DebugServer (docs/TOOLS.md). SLES-54995 only.
"""
import argparse
import struct
import time

from pcsx2_trace_board import STEP, raw_value, registers, step_state
from pcsx2_watch_gold import DebugServer

# Entry address: (name, argument registers after this)
EVENTS = {
    0x00164318: ("turn", ()),
    0x001647F0: ("add", ("a1", "a2", "a3")),  # character, code, duration
    0x00164DC8: ("clear", ("a1",)),
    0x00164D40: ("duration", ("a1", "a2", "a3")),  # character, index, duration
    0x00184708: ("extra", ("a1", "a2")),  # active, notify
    0x001A8DD8: ("swap", ("a1", "a2", "a3", "t0")),  # swap of two gems: x1 y1 x2 y2 (entry, before the penalty)
    0x0015EE90: ("ai_cast", ()),  # monster's cast (before the cost and the cooldown)
    0x001A07E8: ("cast", ("a0",)),  # execution of CastSpell: a0 = spell record (code in the first 4 bytes)
    0x001A92A0: ("after_swap", ()),  # end of the swap (also after the illegal move penalty)
}
PLAYERS = 0x002F5A68
ADD_EFFECT = 0x001647F0   # (players, index, code, duration or -1)
SAFE_RETURN = 0x001835C8  # cStatusEffectManager::vf01, never reached otherwise: return of the call
SYNC_ROLLS = (0x001C13EC, 0x001C00CC)  # return of the draw in PERCENTILE_CHANCE_SYNC and GET_RANDOM_SYNC
CHANCE_ROLLS = (0x001AD244, 0x001AD338)  # return of the extra turn and wildcard rolls in 0x001ac2d8
# Choice of the monster's spell (0x0015ebb8): lines `A type value`.
AI_SITES = {
    0x0015EBB8: "choose",   # entry: difficulty (+0x44 of the game object)
    0x0015EDA4: "roll0",    # roll 1..100 with difficulty 0 (discards if < 50)
    0x0015EDD4: "roll1",    # roll 1..100 with difficulty 1 (discards if < 25)
    0x001BE804: "eval",     # value of EVALUATE_BOARD
    0x0015EE2C: "should",   # answer of ShouldAICastSpell
    # Board evaluation and choice of the move (0x0015e018).
    0x0015E018: "board",    # entry: difficulty, 10 weights, flag and +0x1ae/+0x1b0 of player 0, 72 cells (x, then y)
    0x0015E9D4: "gate",     # difficulty 1: roll 1..100 (< 40 adds the disturbance)
    0x0015E9F0: "noise",    # disturbance of difficulty 0 or 1
    0x0015EB0C: "hero",     # disturbance tied to the values of player 0
    0x0015E914: "best",     # exit: move found, x, y, horizontal, score
}
AI_OBJECT = 0x002F5948
GRID = 0x002F60B8  # pointer to cGridManager
SYNC_DICE_GP_OFFSET = -0x7178  # pointer to a 0x18-byte object, die at +4 (0x001b2958)
MANAGER_GP_OFFSET = -0x75A0  # cStatusEffectManager, 0x001836b0
SPELL_MANAGER = 0x002F5D08  # *(*SPELL_MANAGER): table of 0x30-byte records, first 4 = code
ITEM_TABLE = 0x002F5AF8  # *(*ITEM_TABLE): 0x28-byte records, the first 4 are the code


def code_name(value):
    return struct.pack("<I", value).decode("latin-1")


def players_state(server, gp):
    manager = server.word(gp + MANAGER_GP_OFFSET)
    definitions = server.word(manager) if manager else 0
    players = server.word(PLAYERS)
    begin, end = server.word(players), server.word(players + 4)
    lines = []
    for index, record in enumerate(range(begin, end, 0xA8)):
        data = server.read(record, 0xA8)
        word = lambda offset: struct.unpack_from("<i", data, offset)[0]
        character = word(0)
        stats = struct.unpack("<12i", server.read(character + 0x50, 0x30))  # +0x50 .. +0x7f
        life_max, life = stats[0], stats[3]
        values = [index, data[0x14], life, life_max, *stats[4:12]]
        values += [word(0x68 + k * 4) for k in range(7)] + [word(0x94 + k * 4) for k in range(4)]
        effects = []
        for entry in range(word(0x58), word(0x5C), 8):
            definition, duration = struct.unpack("<2i", server.read(entry, 8))
            effects.append(f"{code_name(server.word(definitions + definition * 0x24))}:{duration}")
        lines.append("E " + " ".join(map(str, values + effects)))
        table = server.word(server.word(ITEM_TABLE))
        slots = struct.unpack("<4i", server.read(character + 0x88, 16))
        items = [code_name(server.word(table + slot * 0x28)) for slot in slots if slot >= 0]
        lines.append(" ".join(["I", str(index), f"L{server.word(character + 0x54)}", *items]))
        lines.append(spell_line(server, index, data))
    return lines


def learned_lines(server):
    """L player CODE...: list +0xd0 of the character (12-byte entries, code at +0), the learned spells."""
    players = server.word(PLAYERS)
    begin, end = server.word(players), server.word(players + 4)
    lines = []
    for index, record in enumerate(range(begin, end, 0xA8)):
        character = server.word(record)
        first, last = server.word(character + 0xD0), server.word(character + 0xD4)
        codes = [code_name(server.word(entry)) for entry in range(first, last, 12)] if 0 < last - first < 12 * 200 else []
        lines.append(" ".join(["L", str(index), *codes]))
    return lines


def spell_line(server, index, data):
    """K player r0 r1 r2 r3 [CODE:base_cooldown:current_cooldown ...]: resistances +0x84 and spells
(+0x28/+0x38/+0x48)."""
    word = lambda offset: struct.unpack_from("<i", data, offset)[0]
    table = server.word(server.word(SPELL_MANAGER))
    def vector(offset):
        begin, end = struct.unpack_from("<2I", data, offset)
        return list(struct.unpack(f"<{(end - begin) // 4}i", server.read(begin, end - begin))) if end > begin else []
    ids, base, current = vector(0x28), vector(0x38), vector(0x48)
    entries = []
    for slot, spell in enumerate(ids):
        code = code_name(server.word(table + spell * 0x30))
        entries.append(f"{code}:{base[slot] if slot < len(base) else -1}:{current[slot] if slot < len(current) else -1}")
    return " ".join(["K", str(index), *[str(word(0x84 + k * 4)) for k in range(4)], *entries])


def call_game_function(server, address, arguments, timeout=5.0):
    """Runs a game function from the point where the CPU is stopped; then restores the registers."""
    regs = server.call("read_registers", category=0)["data"]["GPR"]["regs"]
    saved = [(index, r["value"]) for index, r in enumerate(regs)]
    pc = int(server.call("status")["data"]["pc"], 16)
    for index, value in enumerate(arguments, start=4):  # a0..a3
        server.call("write_register", category=0, index=index, value=hex(value))
    server.call("write_register", category=0, index=31, value=hex(SAFE_RETURN))
    server.call("set_breakpoint", address=SAFE_RETURN)
    server.call("set_pc", value=address)
    server.call("resume")
    end = time.monotonic() + timeout
    try:
        while time.monotonic() < end:
            status = server.call("status")["data"]
            if status["paused"] and int(status["pc"], 16) == SAFE_RETURN:
                return
            time.sleep(0.005)
        raise RuntimeError("la funzione del gioco non è tornata")
    finally:
        server.call("remove_breakpoint", address=SAFE_RETURN)
        for index, value in saved:
            server.call("write_register", category=0, index=index, value=value)
        server.call("set_pc", value=pc)


def inject(server, code, player, copies):
    players = server.word(PLAYERS)
    packed = int.from_bytes(code.encode("ascii"), "little")
    for _ in range(copies):
        call_game_function(server, ADD_EFFECT, [players, player, packed, 0xFFFFFFFFFFFFFFFF])


def set_item_code(server, character, slot, code):
    """Writes the code (4 characters) of the record of the item in position `slot`; returns the old one."""
    table = server.word(server.word(ITEM_TABLE))
    index = struct.unpack("<4i", server.read(character + 0x88, 16))[slot]
    if index < 0:
        raise RuntimeError(f"posizione {slot} senza oggetto")
    address = table + index * 0x28
    old = server.read(address, 4)
    server.call("write_memory", address=address, data=code.encode("ascii").hex())
    return address, old


def has_effect(server, gp, player, code):
    """True if the player has effect `code` (player record +0x58..+0x5c, 8-byte entries)."""
    definitions = server.word(server.word(gp + MANAGER_GP_OFFSET))
    record = server.word(server.word(PLAYERS)) + player * 0xA8
    begin, end = struct.unpack("<2I", server.read(record + 0x58, 8))
    return any(code_name(server.word(definitions + server.word(entry) * 0x24)) == code for entry in range(begin, end, 8))


def hero_character(server):
    players = server.word(PLAYERS)
    return server.word(server.word(players))


def main():
    parser = argparse.ArgumentParser(description=__doc__)
    parser.add_argument("--minutes", type=float, default=30)
    parser.add_argument("--log", required=True)
    parser.add_argument("--inject", action="append", default=[], metavar="CODICE:GIOCATORE:COPIE:DOPO_PASSI")
    parser.add_argument("--keep", action="append", default=[], metavar="CODICE:GIOCATORE")
    parser.add_argument("--feed", metavar="GIOCATORE:VALORE",
                        help="a ogni cambio di turno porta i quattro mana del giocatore a VALORE")
    parser.add_argument("--rune", action="append", default=[], metavar="SLOT:CODICE:DOPO_PASSI")
    args = parser.parse_args()
    runes = [[int(a), c, int(s)] for s, c, a in (item.split(":") for item in args.rune)]
    restore = []
    pending = []
    for item in args.inject:
        code, player, copies, after = item.split(":")
        pending.append([int(after), code, int(player), int(copies)])
    keep = [(code, int(player)) for code, player in (item.split(":") for item in args.keep)]
    feed = tuple(map(int, args.feed.split(":"))) if args.feed else None
    steps = 0

    server = DebugServer()
    sites = {STEP, *EVENTS, *SYNC_ROLLS, *CHANCE_ROLLS, *AI_SITES}
    for address in sites:
        server.call("set_breakpoint", address=address)
    count = 0
    deadline = time.monotonic() + args.minutes * 60
    try:
        with open(args.log, "a", encoding="ascii") as out:
            out.write("\n".join(learned_lines(server)) + "\n")
            while time.monotonic() < deadline:
                status = server.call("status")["data"]
                pc = int(status["pc"], 16)
                if not status["paused"] or pc not in sites:
                    time.sleep(0.01)
                    continue
                values = registers(server)
                if pc in AI_SITES:
                    kind = AI_SITES[pc]
                    if kind == "board":
                        ai = values["a0"]
                        record = server.word(server.word(PLAYERS))
                        total, wins = struct.unpack("<2h", server.read(server.word(record) + 0x1AE, 4))
                        grid = server.read(server.word(GRID), 8 * 0x48)
                        cells = [struct.unpack_from("<i", grid, x * 0x48 + y * 8)[0] for x in range(8) for y in range(9)]
                        value = " ".join(map(str, [server.word(ai + 0x44), *struct.unpack("<10i", server.read(ai, 40)),
                                                   server.read(record + 0x10, 1)[0], total, wins, *cells]))
                    elif kind == "best":
                        data = server.read(server.word(AI_OBJECT), 0x40)
                        x, y = struct.unpack_from("<2i", data, 0x2C)
                        value = " ".join(map(str, [data[0x28], x, y, data[0x34], struct.unpack_from("<i", data, 0x3C)[0]]))
                    elif kind == "choose":
                        value = server.word(values["a0"] + 0x44)
                    elif kind.startswith("roll"):
                        value = values["v0"] & 0xFFFF
                    else:
                        value = struct.unpack("<i", struct.pack("<I", values["v0"] & 0xFFFFFFFF))[0]
                    out.write(f"A {kind} {value}" + chr(10))
                    out.flush()
                    server.call("resume")
                    continue
                if pc in CHANCE_ROLLS:
                    dice = server.word(GRID) + 0x39C
                    out.write(f"C {raw_value(server, dice)} {values['v0'] & 0xFFFF}\n")
                    out.flush()
                    server.call("resume")
                    continue
                if pc in SYNC_ROLLS:
                    dice = server.word(values["gp"] + SYNC_DICE_GP_OFFSET) + 4
                    out.write(f"Y {raw_value(server, dice)} {values['v0'] & 0xFFFF}\n")
                    out.flush()
                    server.call("resume")
                    continue
                if pc == STEP:
                    steps += 1
                    for item in [r for r in runes if steps > r[0]]:
                        runes.remove(item)
                        out.write(f"EVENTO rune {item[1]} {item[2]}\n")
                        restore.append(set_item_code(server, hero_character(server), item[2], item[1]))
                    for item in [i for i in pending if steps > i[0]]:
                        pending.remove(item)
                        out.write(f"EVENTO inject {item[1]} {item[2]} {item[3]}\n")
                        inject(server, item[1], item[2], item[3])
                    for code, player in keep:
                        if not has_effect(server, values["gp"], player, code):
                            out.write(f"EVENTO inject {code} {player} 1" + chr(10))
                            inject(server, code, player, 1)
                    grid = values["a0"]
                    flags = server.read(grid + 0x384, 3)
                    lines = [step_state(server, grid), "F " + " ".join(map(str, flags))]
                else:
                    name, arguments = EVENTS[pc]
                    if name == "turn" and feed:
                        players = server.word(PLAYERS)
                        character = server.word(server.word(players) + 0xA8 * feed[0])
                        server.call("write_memory", address=character + 0x60,
                                    data=struct.pack("<4i", *[feed[1]] * 4).hex())
                    numbers = [
                        code_name(values[r]) if name == "add" and r == "a2"
                        else code_name(server.word(values[r])) if name == "cast"
                        else str(struct.unpack("<i", struct.pack("<I", values[r]))[0])
                        for r in arguments
                    ]
                    lines = [" ".join(["EVENTO", name, *numbers])]
                lines += players_state(server, values["gp"])
                out.write("\n".join(lines) + "\n")
                out.flush()
                count += 1
                server.call("resume")
    finally:
        for address in sites:
            server.call("remove_breakpoint", address=address)
        for address, old in restore:
            server.call("write_memory", address=address, data=old.hex())
        print(f"arresti registrati: {count}")


if __name__ == "__main__":
    main()
