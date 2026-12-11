#!/usr/bin/env python3
"""Preme i pulsanti del pad nel gioco in esecuzione su PCSX2 e fotografa la finestra, senza tastiera né mouse.

Uso: py -3.11 tools/pcsx2_play.py PASSO...
     passo = nome di un pulsante (cross circle square triangle up down left right l1 r1 l2 r2 start select),
             `NOME*N` (lo tiene premuto N fotogrammi, per i cursori che si muovono a scatti), `wait:SECONDI`, `shot:NOME` (salva analysis/ui/shots/NOME.png, solo l'immagine di gioco) o `ram:NOME`
             (i 32 MB in analysis/ui/ram/NOME.bin, da ridisegnare con `menu_screen.py --ram`), `freeze` e `unfreeze`
             (ferma e riprende l'emulatore: cattura e copia della RAM dello stesso istante).
Esempio: py -3.11 tools/pcsx2_play.py triangle wait:1 down cross shot:cittadella

[Letto] 0x001e9f18 legge il pad con 0x00239e90, che compone in 0x00360760 (porta 0) un byte di pressione per pulsante
da +4 a +0x13; subito dopo (0x001ea104) il gioco li usa. Qui ci si ferma lì e si scrive il pulsante voluto.
"""
import subprocess
import sys
import time
from pathlib import Path

from pcsx2_watch_gold import DebugServer

AFTER_READ, PAD = 0x1EA104, 0x360760
BUTTONS = {"l3": 4, "r3": 5, "start": 6, "select": 7, "up": 8, "down": 9, "left": 10, "right": 11, "l1": 12,
           "r1": 13, "l2": 14, "r2": 15, "cross": 16, "square": 17, "circle": 18, "triangle": 19}
HELD_FRAMES = 4  # fotogrammi in cui il pulsante resta premuto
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
                raise RuntimeError("il gioco non legge il pad (è in pausa?)")
    finally:
        server.call("remove_breakpoint", address=AFTER_READ)
        status = server.call("status")["data"]
        if status["paused"]:
            server.call("resume")


def screenshot(name):
    """L'immagine di gioco: 4:3, al centro della finestra, tolte la barra dei menu e quella di stato."""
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
            port = 1 if step.startswith("p2:") else 0  # `p2:cross` preme sul secondo pad
            button, _, frames = step.lower().removeprefix("p2:").partition("*")  # `right*40` tiene premuto 40 fotogrammi
            press(server, button, int(frames) if frames else HELD_FRAMES, port)
            time.sleep(0.6)  # lascia finire l'animazione del menu


if __name__ == "__main__":
    main()
