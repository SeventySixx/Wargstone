#!/usr/bin/env python3
"""Captures from the game the recognised lines and the random draws of the board.

Writes text lines read by tests/replay_board.cpp:
  M x y horizontal length multiplier totals[10] grid[72]
  R 16_bit_value result
  G gem
  S grid[72] queue[64] turn extra n, then for every fighter: team alive xp life
    mana[4] maximum[4] gold skills[7]   (only with --steps: entry of the resolution step) Requires PCSX2 with
    DebugServer (docs/public/TECHNICAL_NOTES.md). SLES-54995 only.
"""
import argparse
import struct
import time

from pcsx2_watch_gold import DebugServer

MATCH = 0x001AC0B8                       # valid line, before applying the multiplier
ROLLS = (0x001A861C, 0x001A8480)         # return of the draw: in game, initial
GEMS = (0x001A86B0,)                     # return of the incoming gem
STEP = 0x001AA6F8                        # resolution step: grid still
MAX_MATCHES = 400


def registers(server):
    regs = server.call("read_registers", category=0)["data"]["GPR"]["regs"]
    return {r["name"]: int(r["value"][-8:], 16) for r in regs}


def match_line(server, values):
    grid, result, stack = values["s2"], values["s6"], values["sp"]
    data = server.read(result, 0x130)
    x, y = struct.unpack_from("<2i", data, 0)
    totals = [struct.unpack_from("<i", data, 0x14 + k * 0x1C)[0] for k in range(10)]
    cells = server.read(grid, 0x240)
    board = [struct.unpack_from("<i", cells, cx * 0x48 + cy * 8)[0] for cx in range(8) for cy in range(9)]
    fields = [x, y, int(data[8] != 0), struct.unpack_from("<i", data, 0xC)[0], server.word(stack + 4)]
    return "M " + " ".join(map(str, fields + totals + board))


def step_state(server, grid):
    cells = server.read(grid, 0x240)
    board = [struct.unpack_from("<i", cells, x * 0x48 + y * 8)[0] for x in range(8) for y in range(9)]
    queue = struct.unpack("<64i", server.read(grid + 0x248, 0x100))
    return "S " + " ".join(map(str, [*board, *queue, *combatants(server)]))


def combatants(server):
    """Turn (singleton at 0x002f5d78) and characters (0xa8-byte records, 0x002f5a68)."""
    turn = server.word(0x002F5D78)
    current = server.word(turn + server.word(turn + 0x24) * 4)
    extra = server.read(turn + 0x2E, 1)[0]
    players = server.word(0x002F5A68)
    begin, end = server.word(players), server.word(players + 4)
    values = [current, extra, (end - begin) // 0xA8]
    for record in range(begin, end, 0xA8):
        character = server.word(record)
        stats = server.read(character + 0x34, 0x50)  # +0x34 .. +0x83
        word = lambda offset: struct.unpack_from("<i", stats, offset - 0x34)[0]
        values += [server.word(record + 0xC), server.read(record + 0x12, 1)[0], word(0x58), word(0x5C),
                   *(word(0x60 + k * 4) for k in range(8)), word(0x80), *(word(0x34 + k * 4) for k in range(7))]
    return values


def last_raw_value(server, grid):
    """Word just consumed from the MT state of the grid die, already tempered."""
    return raw_value(server, grid + 0x38C)


def raw_value(server, dice):
    """Word just consumed from the MT state of a cDice (state at +8), already tempered."""
    state = server.word(dice + 8)
    y = server.word(server.word(state + 0x9C0) - 4)
    y ^= y >> 11
    y ^= (y << 7) & 0x9D2C5680
    y ^= (y << 15) & 0xEFC60000
    y ^= y >> 18
    return y & 0xFFFF


def main():
    parser = argparse.ArgumentParser(description=__doc__)
    parser.add_argument("--minutes", type=float, default=30)
    parser.add_argument("--log", required=True)
    parser.add_argument("--steps", action="store_true", help="record only the state at every resolution")
    args = parser.parse_args()

    server = DebugServer()
    sites = {STEP} if args.steps else {MATCH, *ROLLS, *GEMS}
    for address in sites:
        server.call("set_breakpoint", address=address)
    seen, counts = set(), {"M": 0, "R": 0, "G": 0, "S": 0}
    deadline = time.monotonic() + args.minutes * 60
    try:
        with open(args.log, "a", encoding="ascii") as out:
            while time.monotonic() < deadline:
                status = server.call("status")["data"]
                pc = int(status["pc"], 16)
                if not status["paused"] or pc not in sites:
                    time.sleep(0.01)
                    continue
                values = registers(server)
                if pc == STEP:
                    line = step_state(server, values["a0"])
                elif pc == MATCH:
                    line = match_line(server, values)
                elif pc in ROLLS:
                    grid = server.word(0x002F60B8)
                    line = f"R {last_raw_value(server, grid)} {values['v0'] & 0xFFFF}"
                else:
                    line = f"G {values['v0']}"
                if line[0] != "M" or line not in seen:
                    seen.add(line)
                    counts[line[0]] += 1
                    out.write(line + "\n")
                    out.flush()
                if counts["M"] >= MAX_MATCHES and MATCH in sites:
                    server.call("remove_breakpoint", address=MATCH)
                    sites.discard(MATCH)
                server.call("resume")
    finally:
        for address in sites:
            server.call("remove_breakpoint", address=address)
        print(counts)


if __name__ == "__main__":
    main()
