# Ciclo di battaglia

Codice: `decomp/BattleLoop.{hpp,cpp}`; programma: `tests/play_battle.cpp`. Non ricostruisce una funzione originale:
unisce le parti già analizzate nell'ordine degli stati del tabellone (`cGridManager +0x348`), senza animazioni.

## Uso
Dalla radice del progetto (servono i dati estratti in `analysis/`):

```
build/play_battle.exe                       # si gioca da tastiera contro lo scorpione (MSCO, livello 30)
build/play_battle.exe --monster MOGR --level 20 --seed 5
build/play_battle.exe --auto                # il gioco sceglie anche per l'eroe
```

Comandi, sempre prima la riga e poi la colonna: `row column l|r|u|d` scambia la gemma indicata con quella a
sinistra, destra, in alto, in basso (la riga 1 è in cima); `m N [row] [column]` lancia la magia `N`; `?` suggerimento; `q` esce. Lettere delle gemme: `G` terra, `R` fuoco, `Y` aria,
`B` acqua, `S` teschio, `X` teschio rosso, `*` esperienza, `O` oro, `2`-`8` jolly.

## Ordine delle operazioni
| Passo | Origine | Stato |
|---|---|---|
| Valori dei giocatori, poi `OnStartBattle` di tutti nell'ordine dei giocatori | `0x001636d8` | [Letto] |
| Pesi del mostro, tabellone iniziale | `0x0015c368`, `0x001a8ac0` | [Letto] |
| Chi inizia, poi l'inizio turno del primo (effetti, attese, `OnStartTurn` con turno 0) | `0x00183e90`, `0x00184070` | [Letto] |
| Mostro: prima la scelta della magia, poi la mossa | `0x001aa1d8` | [Letto] |
| Dopo una magia il mostro non muove: la risoluzione azzera il passo (`+0x350`) e passa il turno | `0x001a92a0`, `0x001ab528` | [Letto] |
| Mossa illecita: danno, nessuno scambio, il turno passa | `0x001a8dd8` | [Letto] |
| Linee, premi, jolly, teschi rossi, caduta; alla quinta risoluzione consecutiva esperienza | `0x001aa6f8`, `0x001ac2d8` | [Letto] |
| Coda delle gemme rigenerata a ogni scambio o magia e alla fine di ogni caduta | `0x001a8d50`, `0x001a92a0`, `0x001aa438` | [Letto] |
| Senza mosse possibili: mana di tutti a zero e nuovo tabellone, il turno non passa | `0x001a9e78` | [Letto] |
| Passaggio del turno, effetti, attese, turni extra e saltati | `0x00184098`, `0x00164318` | [Letto] |
| Resistenze ricalcolate ogni 1000 ms circa dai menu di gioco; qui subito prima di ogni lancio | `0x001634e0` | [Letto] |

## Differenze note dal gioco
- I cinque dadi sono indipendenti e partono da un seme scelto: le partite non riproducono quelle del gioco.
- Il disturbo del punteggio del mostro usa un eroe senza statistiche delle battaglie (`+0x1ae`, `+0x1b0`).
- La mossa dell'eroe in `--auto` usa l'intelligenza del mostro: nel gioco l'eroe è il giocatore.
- Manca la cattura.
- A fine partita si eseguono `OnVictory`/`OnDefeat` e si assegnano i premi (`gamedata.md`).
- L'eroe di prova ha apprese le sue magie, non quella della cavalcatura, che costa la metà in più (`SHWL`: 9 fuoco,
  12 aria).
- Non si applica il modificatore di vita del record del giocatore (`+0xa4`, applicato da `0x001636d8`; [Da chiarire]
  da dove venga).

## Verifica
- [Verificato] 300 partite automatiche (60 mostri, 5 semi) arrivano tutte alla fine, senza errori di script.
- [Verificato] Battaglia intera in gioco (2026-12-07, cavaliere contro `MOGR`, `analysis/battle_1.txt`): 92 mosse
  rifatte con `replay_battle`, **91 identiche** per griglia, vita, mana, esperienza, oro, effetti, attese, turno e tiri
  dei dadi delle gemme e del turno extra. Ci sono scambi di entrambi, una mossa illecita, `STRM`, `SFAV`, `SSTU`, `SDIV`
  e `STHU`.
- La mossa diversa (`SDIV`) ha un punto di vita in meno nel gioco: la cura di Favore usa il dado degli script,
  riseminato tra il controllo di resistenza (dove era copiato) e l'esecuzione. Il registratore ora lo copia
  all'esecuzione.
- [Verificato] Seconda battaglia (cavaliere contro `MOGM`, `analysis/battle_2.txt`): **75 mosse su 75 identiche**, con
  `STHR` (bersaglio in griglia), `SCHG` (riga), `SFAV` seguito da `SDIV`, `SSTU` e `STHU` del mostro.
- Quarto errore trovato dalla seconda battaglia: l'esplosione dei teschi rossi era risolta prima dei premi. Nel gioco
  avviene dopo i premi della linea (`0x001acd38`, voce 7), con le gemme vicine ancora sul tabellone: i teschi rossi
  piazzati da `INOB` quando il mostro è colpito possono finire nell'esplosione.
- Tre errori trovati e corretti con il confronto: mancava la rigenerazione della coda nel giro di caduta dopo uno
  scambio; il controllo del lancio maggiorava il costo anche degli incantesimi appresi; `DESTROY_GEM` ignorava gli
  indicatori di turno extra, jolly e moltiplicatori.
- [Pianificato] Confrontare l'inizio della battaglia, un mostro con resistenze e un eroe diverso.

## Punto aperto: ordine di svuotamento delle linee
[Da chiarire] `0x001aa6f8` svuota tutte le linee e poi ne applica gli effetti; `BattleLoop::ResolveMatches` le svuota
una alla volta. Può differire solo con linee che si incrociano (un jolly appena nato può essere cancellato).
