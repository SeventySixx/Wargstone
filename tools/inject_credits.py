"""Fa eseguire 0x0010cd08 (QUEST_ROLL_CREDITS) al gioco con un piccolo trampolino in RAM.

Il server di debug non sposta il PC (write_register su `pc` non ha effetto, [Verificato]), quindi si
sostituisce la `jal 0x00239e90` della lettura del pad (0x001ea0fc) con una `jal` al trampolino, che
salva i registri degli argomenti, chiama 0x0010cd08(0), li ripristina e salta alla funzione originale.
Alla prima esecuzione del trampolino l'istruzione originale viene rimessa a posto."""
import struct, sys, time
sys.path.insert(0, ".")
from pcsx2_watch_gold import DebugServer

PATCH = 0x001EA0FC
ORIGINAL = 0x0C08E7A4  # jal 0x00239e90
TRAMP = 0x01E00000
PAD_READ = 0x00239E90
CREDITS = 0x0010CD08


def sd(rt, off): return 0xFC000000 | (29 << 21) | (rt << 16) | off
def ld(rt, off): return 0xDC000000 | (29 << 21) | (rt << 16) | off


code = [0x27BDFFB0,  # addiu sp,sp,-0x50
        sd(31, 0), sd(4, 8), sd(5, 16), sd(6, 24), sd(7, 32),
        0x0C000000 | (CREDITS >> 2), 0x0000202D,  # jal credits ; daddu a0,zero,zero
        ld(31, 0), ld(4, 8), ld(5, 16), ld(6, 24), ld(7, 32),
        0x27BD0050,  # addiu sp,sp,0x50
        0x08000000 | (PAD_READ >> 2), 0]  # j pad_read ; nop
blob = b"".join(struct.pack("<I", w) for w in code)

s = DebugServer()
assert s.read(TRAMP, len(blob)) in (bytes(len(blob)), blob), "area del trampolino occupata"
assert s.word(PATCH) == ORIGINAL
s.call("write_memory", address=TRAMP, data=blob.hex())
s.call("set_breakpoint", address=TRAMP)
s.call("write_memory", address=PATCH, data=struct.pack("<I", 0x0C000000 | (TRAMP >> 2)).hex())
end = time.time() + 10
while time.time() < end:
    st = s.call("status")["data"]
    if st["paused"] and int(st["pc"], 16) == TRAMP:
        break
    time.sleep(0.02)
else:
    raise SystemExit("trampolino non eseguito")
s.call("write_memory", address=PATCH, data=struct.pack("<I", ORIGINAL).hex())
s.call("remove_breakpoint", address=TRAMP)
s.call("resume")
print("chiamata fatta")
