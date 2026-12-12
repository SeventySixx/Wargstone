"""Chiama 0x0010cd08 (QUEST_ROLL_CREDITS) dal punto in cui il gioco legge il pad, poi ripristina i registri."""
import sys, time
sys.path.insert(0, ".")
from pcsx2_watch_gold import DebugServer
import pcsx2_play as play

s = DebugServer()
A = play.AFTER_READ
s.call("set_breakpoint", address=A)
end = time.time() + 10
while time.time() < end:
    st = s.call("status")["data"]
    if st["paused"] and int(st["pc"], 16) == A:
        break
    time.sleep(0.05)
regs = s.call("read_registers", category=0)["data"]["GPR"]["regs"]
saved = {r["name"]: int(r["value"][-8:], 16) for r in regs}
for n, v in (("pc", 0x10cd08), ("a0", 0), ("ra", A)):
    s.call("write_register", name=n, value=v)
s.call("resume")
end = time.time() + 10
while time.time() < end:
    st = s.call("status")["data"]
    if st["paused"] and int(st["pc"], 16) == A:
        break
    time.sleep(0.05)
for n, v in saved.items():
    if n not in ("zero", "pc"):
        s.call("write_register", name=n, value=v)
s.call("remove_breakpoint", address=A)
s.call("resume")
print("chiamata fatta")
if len(sys.argv) > 1:
    for k in range(int(sys.argv[1])):
        time.sleep(0.3)
        play.screenshot(f"cn{k}")
