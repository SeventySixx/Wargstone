#!/usr/bin/env python3
"""Records the value of the gold before and after the modifier (vf09), with PCSX2 and DebugServer.

Puts breakpoints on the virtual call and on the return instruction in the board
(0x001ACD38) and at the end of battle (cVictoryMenu::vf19). SLES-54995 only.
"""
import argparse
import json
import struct
import time

from pcsx2_watch_gold import DebugServer

CALL_SITES = {0x001AD074: "board", 0x0015A504: "victory", 0x0015A87C: "victory_bonus"}
RETURN_SITES = {call + 8: name for call, name in CALL_SITES.items()}


def registers(server):
    regs = server.call("read_registers", category=0)["data"]["GPR"]["regs"]
    return {r["name"]: int(r["value"][-8:], 16) for r in regs}


def main():
    parser = argparse.ArgumentParser(description=__doc__)
    parser.add_argument("--minutes", type=float, default=60)
    parser.add_argument("--log", required=True, help="file JSON Lines su cui registrare gli eventi")
    args = parser.parse_args()

    server = DebugServer()
    sites = [*CALL_SITES, *RETURN_SITES]
    for address in sites:
        server.call("set_breakpoint", address=address)
    deadline = time.monotonic() + args.minutes * 60
    try:
        while time.monotonic() < deadline:
            status = server.call("status")["data"]
            pc = int(status["pc"], 16)
            if not status["paused"] or pc not in sites:
                time.sleep(0.05)
                continue
            values = registers(server)
            if pc in CALL_SITES:
                record = {"event": "call", "site": CALL_SITES[pc], "type": values["a1"],
                          "value": values["a2"], "character": values["a3"]}
                # s1 is the character object; +0x88 are the four item indices.
                slots = server.call("read_memory", address=values["s1"] + 0x88, length=16)["hex"]
                record["items"] = list(struct.unpack("<4i", bytes.fromhex(slots)))
            else:
                record = {"event": "return", "site": RETURN_SITES[pc], "value": values["v0"]}
            line = json.dumps({"time": time.strftime("%H:%M:%S"), **record})
            print(line, flush=True)
            with open(args.log, "a", encoding="utf-8") as out:
                out.write(line + "\n")
            server.call("resume")
            time.sleep(0.05)
    finally:
        for address in sites:
            server.call("remove_breakpoint", address=address)


if __name__ == "__main__":
    main()
