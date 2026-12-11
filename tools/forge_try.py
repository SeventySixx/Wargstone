"""Prova: scrive tre gemme uguali nella riga bassa della forgia, vicino a un'incudine, e fa una mossa."""
import sys,time
import play_battle as pb, battle_screen as battle
from pcsx2_watch_gold import DebugServer
s=DebugServer()
base=s.word(battle.gp_global(s,0x1A87D0))
g=pb.grid(s)[0]
print("riga bassa", g[7], "altre incudini", [(r,c) for r in range(8) for c in range(8) if g[r][c] in (17,18,19) and r<7])
cols=[int(x) for x in sys.argv[1].split(",")]; kind=int(sys.argv[2])
for c in cols: s.call("write_memory",address=base+c*72+8*8,data="%02x"%kind)
sys.argv=["x","1"]; pb.SKULL=17; pb.main(); time.sleep(3)
g=pb.grid(s)[0]; print("dopo", g[7])
