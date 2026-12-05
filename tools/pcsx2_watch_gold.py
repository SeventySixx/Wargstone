#!/usr/bin/env python3
"""Registra chi scrive l'oro dell'eroe, tramite il DebugServer di PCSX2-MCP.

Cerca in memoria gli oggetti cHero (valore del vptr in +0xAC), mette un watchpoint in scrittura
sull'oro (+0x80), a ogni arresto annota istruzione, valori e chiamanti, poi riprende il gioco.
Richiede la copia di PCSX2 con DebugServer (docs/TOOLS.md). Solo SLES-54995.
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
    # Lo store può trovarsi nel delay slot dell'istruzione indicata dal PC.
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
    """Attende gli arresti; se rescan, aggiorna i watchpoint quando l'eroe viene riallocato."""
    watched = set()
    next_scan = 0
    while time.monotonic() < deadline:
        # In memoria possono esserci più oggetti cHero, anche creati dopo: riscansionare sempre.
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
                # Arresto non causato dai watchpoint (per esempio pausa manuale): non intervenire.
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
    # Un watchpoint scattato durante la chiusura non deve lasciare il gioco in pausa.
    time.sleep(0.2)
    if server.call("status")["data"]["paused"] and int(describe_hit(server).get("target", "0"), 16) in watched:
        server.call("resume")


def main():
    parser = argparse.ArgumentParser(description=__doc__)
    parser.add_argument("--minutes", type=float, default=60)
    parser.add_argument("--log", help="file JSON Lines su cui registrare gli eventi")
    parser.add_argument("--address", type=lambda s: int(s, 16), help="sorveglia solo questo indirizzo")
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
