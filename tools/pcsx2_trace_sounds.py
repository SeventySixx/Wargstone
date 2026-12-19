#!/usr/bin/env python3
"""Records the sounds requested by the game: breakpoint on 0x00212b70, sound name in a0.

Usage: py -3.11 -u tools/pcsx2_trace_sounds.py [--log FILE] [--minutes N]
It is interrupted with Ctrl+C; at the end it removes the breakpoint and resumes the emulator.
The game slows down for an instant at every sound. The caller (ra) lets you understand which code requested the sound.
"""
import argparse
import sys
import time
from pathlib import Path

sys.path.insert(0, str(Path(__file__).parent))
from pcsx2_watch_gold import DebugServer  # noqa: E402

SOUND_FUNCTION = 0x00212B70


def registers(server):
    regs = server.call("read_registers", category=0)["data"]["GPR"]["regs"]
    return {r["name"]: int(r["value"][-8:], 16) for r in regs}


def main():
    parser = argparse.ArgumentParser(description=__doc__)
    parser.add_argument("--log")
    parser.add_argument("--minutes", type=float, default=30)
    args = parser.parse_args()
    out = open(args.log, "w", encoding="utf-8") if args.log else None
    server = DebugServer()
    server.call("set_breakpoint", address=SOUND_FUNCTION)
    start = time.time()
    try:
        while time.time() - start < args.minutes * 60:
            status = server.call("status")["data"]
            if status["paused"] and int(status["pc"], 16) == SOUND_FUNCTION:
                regs = registers(server)
                raw = server.read(regs["a0"], 96)
                if len(raw) > 2 and raw[1] == 0 and raw[3:4] == b"\0":  # [Hypothesis] 16-bit text
                    name = raw.decode("utf-16-le", "replace").split("\0")[0]
                else:
                    name = raw.split(b"\0")[0].decode("latin-1")
                line = f"{time.time() - start:8.2f}  {name:<28} ra=0x{regs['ra']:08x}"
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
        server.call("remove_breakpoint", address=SOUND_FUNCTION)
        if server.call("status")["data"]["paused"]:
            server.call("resume")


if __name__ == "__main__":
    main()
