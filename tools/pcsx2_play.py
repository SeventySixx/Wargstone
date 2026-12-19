#!/usr/bin/env python3
"""Presses the pad buttons in the game running on PCSX2 and photographs the window, without keyboard or mouse.

Usage: py -3.11 tools/pcsx2_play.py STEP...
     step = name of a button (cross circle square triangle up down left right l1 r1 l2 r2 start select),
             `NAME*N` (holds it for N frames, for cursors that move in steps), `wait:SECONDS`, `shot:NAME` (saves
             analysis/ui/shots/NAME.png, only the game image) or `ram:NAME`
             (the 32 MB into analysis/ui/ram/NAME.bin, to redraw with `menu_screen.py --ram`), `freeze` and `unfreeze`
             (stops and resumes the emulator: capture and RAM copy of the same instant). Example: py -3.11
             tools/pcsx2_play.py triangle wait:1 down cross shot:cittadella

[Read] 0x001e9f18 reads the pad with 0x00239e90, which composes at 0x00360760 (port 0) one pressure byte per button from
+4 to +0x13; right after (0x001ea104) the game uses them. Here we stop there and write the wanted button.
"""
import subprocess
import sys
import time
from pathlib import Path

from pcsx2_watch_gold import DebugServer

AFTER_READ, PAD = 0x1EA104, 0x360760
BUTTONS = {"l3": 4, "r3": 5, "start": 6, "select": 7, "up": 8, "down": 9, "left": 10, "right": 11, "l1": 12,
           "r1": 13, "l2": 14, "r2": 15, "cross": 16, "square": 17, "circle": 18, "triangle": 19}
HELD_FRAMES = 4  # frames for which the button stays pressed
SHOTS = Path("analysis/ui/shots")


def press(server, button, frames=HELD_FRAMES, port=0):
    address = PAD + 0x14 * port + BUTTONS[button]
    server.call("set_breakpoint", address=AFTER_READ)
    try:
        done, deadline = 0, time.time() + 5
        while done < frames:
            status = server.call("status")["data"]
            if status["paused"] and int(status["pc"], 16) == AFTER_READ:
                server.call("write_memory", address=address, data="ff")
                server.call("resume")
                done += 1
            elif time.time() > deadline:
                raise RuntimeError("the game is not reading the pad (is it paused?)")
    finally:
        server.call("remove_breakpoint", address=AFTER_READ)
        status = server.call("status")["data"]
        if status["paused"]:
            server.call("resume")


def screenshot(name):
    """The game image: 4:3, in the centre of the window, without the menu bar and the status bar."""
    from PIL import Image
    SHOTS.mkdir(parents=True, exist_ok=True)
    out = (SHOTS / f"{name}.png").resolve()
    subprocess.run(["powershell", "-NoProfile", "-ExecutionPolicy", "Bypass", "-File",
                    str(Path(__file__).with_name("pcsx2_capture.ps1")), "-Out", str(out)], check=True)
    whole = Image.open(out).convert("RGB")
    top, bottom = 20, whole.height - 28
    width = round((bottom - top) * 1.336)
    left = (whole.width - width) // 2
    whole.crop((left, top, left + width, bottom)).save(out)
    return out


def dump(server, name):
    folder = Path("analysis/ui/ram")
    folder.mkdir(parents=True, exist_ok=True)
    data = b"".join(server.read(address, 0x10000) for address in range(0, 0x2000000, 0x10000))
    (folder / f"{name}.bin").write_bytes(data)


def main():
    server = DebugServer()
    for step in sys.argv[1:]:
        if step.startswith("wait:"):
            time.sleep(float(step[5:]))
        elif step.startswith("shot:"):
            print(screenshot(step[5:]))
        elif step == "freeze":
            server.call("pause")
            time.sleep(0.5)
        elif step == "unfreeze":
            server.call("resume")
        elif step.startswith("ram:"):
            dump(server, step[4:])
        else:
            port = 1 if step.startswith("p2:") else 0  # `p2:cross` presses on the second pad
            button, _, frames = step.lower().removeprefix("p2:").partition("*")  # `right*40` holds for 40 frames
            press(server, button, int(frames) if frames else HELD_FRAMES, port)
            time.sleep(0.6)  # lets the menu animation finish


if __name__ == "__main__":
    main()
