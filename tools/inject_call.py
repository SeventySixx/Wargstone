"""Fa chiamare al gioco una sua funzione con un piccolo trampolino in RAM: inject_call.py INDIRIZZO [a0 [a1 [a2 [a3]]]].

Il server di debug non sposta il PC (write_register su `pc` non ha effetto, [Verificato]), quindi si
sostituisce la `jal 0x00239e90` della lettura del pad (0x001ea0fc) con una `jal` al trampolino, che
salva i registri degli argomenti, chiama la funzione, li ripristina e salta alla funzione originale.
Alla prima esecuzione del trampolino l'istruzione originale viene rimessa a posto."""
import struct, sys, time
sys.path.insert(0, ".")
from pcsx2_watch_gold import DebugServer

PATCH = 0x001EA0FC
ORIGINAL = 0x0C08E7A4  # jal 0x00239e90
TRAMP = 0x01E00000
PAD_READ = 0x00239E90
TARGET = int(sys.argv[1], 0)
ARGS = ([int(a, 0) for a in sys.argv[2:6]] + [0] * 4)[:4]


def sd(rt, off): return 0xFC000000 | (29 << 21) | (rt << 16) | off
def ld(rt, off): return 0xDC000000 | (29 << 21) | (rt << 16) | off


code = [0x27BDFFB0,  # addiu sp,sp,-0x50
        sd(31, 0), sd(4, 8), sd(5, 16), sd(6, 24), sd(7, 32),
        *[w for reg, value in zip((4, 5, 6, 7), ARGS)
          for w in (0x3C000000 | (reg << 16) | (value >> 16), 0x34000000 | (reg << 21) | (reg << 16) | (value & 0xFFFF))],
        0x0C000000 | (TARGET >> 2), 0,  # jal ; nop
        ld(31, 0), ld(4, 8), ld(5, 16), ld(6, 24), ld(7, 32),
        0x27BD0050,  # addiu sp,sp,0x50
        0x08000000 | (PAD_READ >> 2), 0]  # j pad_read ; nop
blob = b"".join(struct.pack("<I", w) for w in code)

s = DebugServer()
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
