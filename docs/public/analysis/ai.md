# Intelligenza artificiale del mostro

Codice: `decomp/MonsterAI.{hpp,cpp}`. Nomi nostri: l'oggetto non ha nome nell'RTTI. Scelta dell'incantesimo:
`spells.md`.

## Oggetto (`*0x002f5948`, 0x4c byte, creato da `0x0015c290`) — [Letto]
| Offset | Contenuto |
|---|---|
| `+0x00..+0x24` | 10 pesi, uno per voce di `LineMatch::totals` |
| `+0x28` | mossa trovata |
| `+0x2c`, `+0x30`, `+0x34` | mossa migliore: x, y, orizzontale |
| `+0x3c` | punteggio migliore |
| `+0x40` | slot dell'incantesimo scelto |
| `+0x44` | difficoltà |

## Funzioni
| Indirizzo | Ruolo |
|---|---|
| `0x0015c300` | pesi base: `2, 2, 2, 2, 10, 1, 1, 20, 20, 20` |
| `0x0015c368` | pesi a inizio battaglia |
| `0x0015e018` | valutazione del tabellone e mossa migliore (usata da `EVALUATE_BOARD`, `0x001be7e8`) |
| `0x0015e920` | punteggio di una linea |
| `0x0015eb30` | esegue la mossa migliore (`0x001a8dd8`) |

- [Letto] Pesi: per ogni giocatore senza controllo si sommano per elemento i costi dei suoi incantesimi; per ogni
  elemento con somma > 0, `totale / somma` (intero) < 3 aggiunge 2, ≤ 4 aggiunge 1. Poi a ogni peso si tira -2..2:
  difficoltà 0 aggiunge il doppio, 1 il valore, altre nulla; minimo 1. I pesi letti in una battaglia (`2,1,2,3,9,3,1,18,19,18`
  con `SHID`, difficoltà 1) sono compatibili; il tiro in sé non è stato registrato.
- [Verificato] Valutazione: righe 1..8, colonne 0..7; per ogni cella lo scambio con la cella a destra e poi con quella
  sotto (`y+1`). Si controllano le linee che iniziano nelle posizioni delle tabelle `0x002dd7a8`, `0x002dd7b8`,
  `0x002dd7e8`, `0x002dd818`; il punteggio dello scambio è la somma di quelli delle linee; vince il primo massimo
  (senza scambi utili: -10000).
- [Verificato] Punteggio di una linea: riga iniziale + 3·lunghezza + Σ totale·peso; +30 da 4 in su, altri +30 da 5.
  Difficoltà 0: + tiro -50..50; difficoltà 1: tiro 1..100 e, se < 40, + tiro -20..20.
- [Letto] Se la difficoltà è < 2 e il giocatore 0 ha il controllo, + tiro -n..n con n calcolato da `personaggio+0x1b0`
  (v) e `+0x1ae` (t): v < 5 → 50-10v; v < t/4 → 20(t/4-v)+30; v < t/2 → 15(t/2-v)+20; v < 3t/4 → 10(3t/4-v)+10;
  altrimenti 0. [Verificato] il ramo v < 3t/4 (t = 169, v = 124, n = 30). [Letto] t sono le battaglie combattute (`0x00193cd0` lo aumenta a
  ogni inizio battaglia). [Ipotesi] v sono quelle vinte: il disturbo cresce quando il giocatore perde spesso.

## Verifica in gioco (2026-12-07)
Registrazione `analysis/board_move.txt` (non versionata), difficoltà 1. Il tracciatore scrive `A board` (difficoltà,
pesi, valori del giocatore 0, griglia), `A gate`/`noise`/`hero` (tiri) e `A best` (esito); `replay_board` rifà ogni
valutazione con gli stessi tiri.
- 38/38 valutazioni identiche (punteggio e mossa), 335 tiri consumati nell'ordine previsto.
- 6/6 mosse eseguite dal mostro coincidono con la mossa dell'ultima valutazione.
- Ampiezze dei tiri (il replay riusa i risultati registrati, quindi vanno controllate a parte): 142 tiri dell'eroe tra
  -30 e 30, estremi compresi; 51 tiri di disturbo tra -19 e 20; i tiri 1..100 sotto 40 sono 51, quanti i disturbi.
- La funzione è chiamata anche durante il turno dell'eroe; [Ipotesi] per il suggerimento di mossa (chiamante non letto).

## Non verificato
Difficoltà 0 e ≥ 2, linee con jolly durante la valutazione (bonus ai jolly del giocatore usato da `0x001abad8`), rami
del disturbo diversi da quello osservato, calcolo dei pesi con il suo tiro.
