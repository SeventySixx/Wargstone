#!/usr/bin/env python3
"""Registra ogni riproduzione di suono al livello più basso (0x00210788) con il chiamante (ra).

Uso: py -3.11 -u tools/pcsx2_trace_play.py [--log FILE] [--minutes N]
I suoni passati per nome (0x00212b70) hanno ra=0x00212ba8; gli altri non passano da lì. [Verificato] 2026-12-16.
"""
import argparse
import sys
import time
from pathlib import Path

sys.path.insert(0, str(Path(__file__).parent))
from pcsx2_watch_gold import DebugServer  # noqa: E402

PLAY = 0x00210788


def main():
    parser = argparse.ArgumentParser(description=__doc__)
    parser.add_argument("--log")
    parser.add_argument("--minutes", type=float, default=30)
    args = parser.parse_args()
    out = open(args.log, "w", encoding="utf-8") if args.log else None
    server = DebugServer()
    server.call("set_breakpoint", address=PLAY)
    start = time.time()
    try:
        while time.time() - start < args.minutes * 60:
            status = server.call("status")["data"]
            if status["paused"] and int(status["pc"], 16) == PLAY:
                regs = {r["name"]: int(r["value"][-8:], 16)
                        for r in server.call("read_registers", category=0)["data"]["GPR"]["regs"]}
                line = f"{time.time() - start:8.2f}  ra=0x{regs['ra']:08x} a0=0x{regs['a0']:08x} a1=0x{regs['a1']:08x}"
                print(line, flush=True)
                if out:
                    out.write(line + "\n")
                    out.flush()
                server.call("resume")
            else:
                time.sleep(0.005)
    except KeyboardInterrupt:
        pass
    finally:
        server.call("remove_breakpoint", address=PLAY)
        if server.call("status")["data"]["paused"]:
            server.call("resume")


if __name__ == "__main__":
    main()
