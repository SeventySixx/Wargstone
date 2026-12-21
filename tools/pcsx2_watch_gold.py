#!/usr/bin/env python3
"""Records who writes the hero's gold, through the DebugServer of PCSX2-MCP.

It looks in memory for the cHero objects (vptr value at +0xAC), puts a write watchpoint on the gold (+0x80), at every
stop notes instruction, values and callers, then resumes the game. Requires the copy of PCSX2 with DebugServer
(docs/public/TECHNICAL_NOTES.md). SLES-54995 only.
"""
import argparse
import json
import socket
import struct
import time

HERO_VPTR = 0x002C9E78
VPTR_OFFSET = 0xAC
GOLD_OFFSET = 0x80
MAX_GOLD = 99999
RAM_START, RAM_END, CHUNK = 0x00300000, 0x02000000, 0x10000
STORE_OPCODES = {0x28: "sb", 0x29: "sh", 0x2B: "sw", 0x3F: "sd", 0x1F: "sq"}


class DebugServer:
    def __init__(self, port=21512):
        self.stream = socket.create_connection(("127.0.0.1", port), timeout=30).makefile("rwb")

    def call(self, cmd, **params):
        self.stream.write((json.dumps({"cmd": cmd, **params}) + "\n").encode())
        self.stream.flush()
        reply = json.loads(self.stream.readline().decode("latin-1"))
        if not reply.get("ok"):
            raise RuntimeError(f"{cmd}: {reply.get('error')}")
        return reply

    def read(self, address, length):
        return bytes.fromhex(self.call("read_memory", address=address, length=length)["hex"])

    def word(self, address):
        return struct.unpack("<I", self.read(address, 4))[0]


def find_gold_addresses(server):
    needle = struct.pack("<I", HERO_VPTR)
    found = []
    for base in range(RAM_START, RAM_END, CHUNK):
        data = server.read(base, CHUNK)
        position = data.find(needle)
        while position >= 0:
            gold = base + position - VPTR_OFFSET + GOLD_OFFSET
            if position % 4 == 0 and server.word(gold) <= MAX_GOLD:
                found.append(gold)
            position = data.find(needle, position + 1)
    return found


def describe_hit(server):
    status = server.call("status")["data"]
    pc = int(status["pc"], 16)
    regs = server.call("read_registers", category=0)["data"]["GPR"]["regs"]
    values = {r["name"]: int(r["value"][-8:], 16) for r in regs}
    hit = {"pc": f"0x{pc:08x}", "ra": f"0x{values['ra']:08x}"}
    # The store may be in the delay slot of the instruction indicated by the PC.
    for address in (pc, pc + 4):
        code = server.word(address)
        if code >> 26 in STORE_OPCODES:
            names = [r["name"] for r in regs]
            source = names[(code >> 16) & 31]
            base = names[(code >> 21) & 31]
            offset = (code & 0xFFFF) - ((code & 0x8000) << 1)
            hit.update(
                store_at=f"0x{address:08x}",
                instruction=f"{STORE_OPCODES[code >> 26]} {source},{offset}({base})",
                target=f"0x{(values[base] + offset) & 0xFFFFFFFF:08x}",
                value=values[source],
            )
            break
    frames = server.call("get_backtrace", max_frames=6)["frames"]
    hit["backtrace"] = [f"{f['entry']}@{f['pc']}" for f in frames]
    return hit


def watch(server, addresses, deadline, log, rescan):
    """Waits for the stops; if rescan, updates the watchpoints when the hero is reallocated."""
    watched = set()
    next_scan = 0
    while time.monotonic() < deadline:
        # There may be several cHero objects in memory, also created later: always rescan.
        if rescan and time.monotonic() >= next_scan:
            addresses = find_gold_addresses(server)
            next_scan = time.monotonic() + 20
        if set(addresses) != watched:
            for address in watched - set(addresses):
                server.call("remove_memcheck", address=address, end=address + 4)
            for address in set(addresses) - watched:
                server.call("set_memcheck", address=address, end=address + 4, type="write", action="break")
                log({"event": "watch", "address": f"0x{address:08x}", "gold": server.word(address)})
            watched = set(addresses)
        if server.call("status")["data"]["paused"]:
            hit = describe_hit(server)
            target = int(hit.get("target", "0"), 16)
            if target not in watched:
                # Stop not caused by the watchpoints (for example manual pause): do not intervene.
                time.sleep(0.5)
                continue
            hit["gold_before"] = server.word(target)
            server.call("resume")
            time.sleep(0.2)
            hit["gold_after"] = server.word(target)
            log({"event": "write", **hit})
        time.sleep(0.05)
    for address in watched:
        server.call("remove_memcheck", address=address, end=address + 4)
    # A watchpoint triggered during closing must not leave the game paused.
    time.sleep(0.2)
    if server.call("status")["data"]["paused"] and int(describe_hit(server).get("target", "0"), 16) in watched:
        server.call("resume")


def main():
    parser = argparse.ArgumentParser(description=__doc__)
    parser.add_argument("--minutes", type=float, default=60)
    parser.add_argument("--log", help="JSON Lines file to record the events to")
    parser.add_argument("--address", type=lambda s: int(s, 16), help="watch only this address")
    args = parser.parse_args()

    def log(record):
        line = json.dumps({"time": time.strftime("%H:%M:%S"), **record})
        print(line, flush=True)
        if args.log:
            with open(args.log, "a", encoding="utf-8") as out:
                out.write(line + "\n")

    addresses = [args.address] if args.address else []
    watch(DebugServer(), addresses, time.monotonic() + args.minutes * 60, log, rescan=not args.address)


if __name__ == "__main__":
    main()
