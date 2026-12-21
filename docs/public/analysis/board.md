# Regole del tabellone — analisi preliminare

Rilevazioni del 2026-12-05 su `SLES_549.95`. La parte 1 è stata confrontata col disassemblato ([Letta])
e in parte col gioco in esecuzione (vedi «Verifica in gioco»); il resto è letto solo nel decompilato
([Ipotesi]). I nomi senza classe sono descrittivi e non ancora applicati in Ghidra.

## Codici delle gemme — [Verificato] negli script del gioco (nomi originali)
| Valore | Nome | Nota |
|---|---|---|
| 0 | `GEM_EMPTY` | |
| 1 | `GEM_EARTH` / `GEM_GREEN` | mana |
| 2 | `GEM_FIRE` / `GEM_RED` | mana |
| 3 | `GEM_AIR` / `GEM_YELLOW` | mana |
| 4 | `GEM_WATER` / `GEM_BLUE` | mana |
| 5 | `GEM_SKULL` | danno ([Ipotesi]) |
| 6 | `GEM_STAR` / `GEM_XP` | esperienza ([Ipotesi]) |
| 7 | `GEM_GOLD` | oro |
| 8-14 | `GEM_WILDCARDx2` … | moltiplicatori; nel codice valori da ×2 a ×8 |
| 15 | `GEM_REDSKULL` | teschio rosso |
| 16, 17 | senza nome trovato | [Da chiarire]; 17 sostituisce il jolly quando la modalità vale 5 |

## Griglia (`cGridManager`, nome di classe originale)
- Singleton: `0x001a87d0`, puntatore a `0x002f60b8`, oggetto di `0x414` byte; 258 riferimenti.
- Cella `(x, y)`: intero a `oggetto + x*0x48 + y*8`, con `x` 0-7 e `y` 0-8. Nelle 8 byte della cella
  seguono due byte di stato ([Da chiarire]).
- Lua (`GET_GEM` `0x001bf008`, `SET_GEM` `0x001c16c0`): `x` 1-8 (il C++ sottrae 1), `y` passato com'è; gli
  script usano 1-8.
- [Verificato] a schermo: `x` va da sinistra a destra, `y` dall'alto in basso; la riga 1 è la prima
  visibile. La riga 0 sta sopra il tabellone ed è [Ipotesi] il punto d'ingresso delle gemme nuove. `SET_GEM` non controlla i limiti.
- `+0x248`: 64 interi, gemme in arrivo ([Ipotesi]). `+0x38c`: generatore casuale (`cDice`).

## Funzioni individuate
| Indirizzo | Ruolo ([Ipotesi]) | Righe decompilate |
|---|---|---|
| `0x001aba00` | due gemme sono compatibili? | 20 |
| `0x001aba90` | la gemma è un jolly (8-14)? | 3 |
| `0x001abad8` | riconosce una linea da una cella, in orizzontale o verticale | 210 |
| `0x001ac118` | accumula l'effetto di una gemma abbinata | 80 |
| `0x001ac2d8` | risolve un gruppo abbinato | 310 |
| `0x001acd38` | assegna i premi (oro [Verificata], vedi `hero_gold.md`) | circa 350 |
| `0x001aa6f8` | passo principale di risoluzione | 650 |
| `0x001a9cc0` | aggiornamento per fotogramma, chiama il passo principale | 60 |
| `0x001a8ac0` | riempimento iniziale senza linee già pronte | 90 |
| `0x001a8408` | gemma casuale per il riempimento iniziale | 40 |
| `0x001a8570`, `0x001a8d50` | gemme in arrivo durante la partita | 70 |
| `0x001a84f0` | scelta del moltiplicatore | 20 |
| `0x001a95a8` | `DESTROY_GEM`: distrugge una cella applicandone l'effetto | 95 |
| `0x001a9570` | `DELETE_GEM`: svuota la cella senza effetto | 15 |

Classi di movimento (originali): `cGemMovement`, `...Swap`, `...Illegal`, `...Gravity`, `...ManaDrain`,
`cGemMovementManager` (`0x001a7260`-`0x001a7c78`). Sembrano soprattutto animazione: da verificare
quanto contengano di regole.

## Regole della parte 1 — [Letta]
### Compatibilità (`0x001aba00`)
Compatibili se: uguali; oppure teschio e teschio rosso; oppure jolly e gemma di mana (1-4). Il vuoto
non è compatibile con nulla.

### Linee (`0x001abad8`)
Lunghezza da 3 a 8, cercata solo in avanti dalla cella di partenza; le gemme successive si confrontano
con un riferimento, che è la cella di partenza o, se questa è un jolly, la prima gemma non jolly (deve
essere di mana). La cella precedente compatibile col riferimento fa scartare il caso. In verticale una linea può
partire dalla riga 0, ma il passo di risoluzione cerca solo partenze nelle righe 1-8. I contatori sono moltiplicati tutti per il moltiplicatore della linea.

### Effetto (`0x001ac118`)
Ogni gemma incrementa il contatore del suo tipo. Il teschio rosso conta 5 teschi e ne registra la
posizione. I jolly moltiplicano tra loro (×2 … ×8); se ce n'è almeno uno, il moltiplicatore viene
aumentato di una percentuale legata a una statistica (`0x001869a8`, argomento 6), arrotondando in su.

### Gemme casuali
Estrazione intera con `0x00208548(dado, min, max)`, estremi inclusi.

### Generatore (`cDice`, nome originale)
- Oggetto di `0x10` byte: due parole del generatore di riserva, puntatore allo stato MT (`+8`), vtable.
- Con lo stato MT (il caso del costruttore `0x00208098`): MT19937, uscita ridotta a 16 bit (`0x002085e0`);
  semina `init_genrand` (`0x002a8d28`) e `init_by_array` (`0x002a8b00`, `0x00208170`), ricarica `0x002a8da0`.
  [Ipotesi] sia la libreria pubblica `MersenneTwister.h` di R. J. Wagner.
- Seme: tenta di leggere un file (stringa a `0x002e9050`), altrimenti combina ora e clock (`0x002a8eb8`).
- Faccia: `valore * facce / 0xFFFF + 1`, limitata a `1..facce` (`0x00208460`).

| Gemma | Iniziale (1-99) | In partita (1-101, o 1-102 in modalità 5) |
|---|---|---|
| ciascun mana, teschio, oro, esperienza | 14 | 14 |
| teschio rosso | 1 | 1 |
| jolly (modalità 5: gemma 17) | — | 2 (3) |

Moltiplicatore del jolly, su 1-100: ×2 25, ×3 30, ×4 20, ×5 12, ×6 8, ×7 3, ×8 2.

Uno script può sostituire l'estrazione (`0x001bb468`); la modalità è il campo `+0x1c` del singleton di
`0x00165ab8` ([Da chiarire] i valori).

## Parte 2: turno, scambio, caduta
### Stato del tabellone (`+0x348`, aggiornato da `0x001a9cc0`) — [Ipotesi]
| Valore | Funzione | Significato |
|---|---|---|
| 1 | `0x001aa6f8` | cerca e risolve le linee |
| 2 | `0x001aa438` | caduta e animazioni |
| 5 | `0x001aa1d8` | attesa della mossa (giocatore o IA) |
| 6, 7 | `0x001a9e78` | nessuna mossa possibile: mana azzerato, tabellone rifatto |
| 8 | — | fine |

### Risoluzione (`0x001aa6f8`, `0x001ac2d8`) — [Ipotesi]
- Righe 1-8, `x` 0-7, orizzontale poi verticale; prima si raccolgono tutte le linee, poi si risolvono. Una
  gemma comune a due linee conta in entrambe.
- Linea di almeno 4: turno extra. Almeno 5: la terza cella riceve un jolly casuale (`0x001a84f0`).
  Entrambe dipendono dal flag `+0x389`; nelle modalità 5 e 6 (`0x00165ab8`, `+0x1c`) il comportamento cambia.
- `+0x3ac` conta le risoluzioni consecutive; alla quinta `0x001ab6d8` assegna 100 a un campo del
  personaggio (parte 3).

### Teschi rossi — [Verificato] in due casi (`0x001acd38`)
- Un teschio rosso abbinato svuota il quadrato 3x3 intorno a sé (righe 1-8). [Letta] le celle di una linea
  dello stesso passo sono escluse; ogni gemma distrutta è accumulata come gruppo di una sola cella; un
  teschio rosso colpito esplode a sua volta. I premi sono della parte 3.
- [Verificato, 2026-12-07] Ordine: celle della linea svuotate, premi (voci 0-6), poi l'esplosione alla voce 7. Le celle
  raggiunte si svuotano insieme e si premiano una per una; un teschio rosso tra queste esplode quando è premiato
  (`cGridManager::ClearLine`, `Blast`, `ResolveExplosion`).
- [Letto] `0x001acd38`: per le gemme esplose i dadi e i bonus di abilità sono spenti (`+0x384..+0x386`); ognuna
  passa da `0x001ac2d8` come gruppo di una cella, quindi ha la sua scritta «+N» (anche nel porting).

### Verifica in gioco — 2026-12-05
`tools/pcsx2_trace_board.py --steps`: 41 passi di risoluzione, dai quali 23 griglie previste da quella
precedente. Con linee, rimozione, caduta, coda ed esplosioni ricostruite, 23 su 23 coincidono (il valore
di un eventuale jolly creato non è confrontato). Le linee dei passi sono 26 da 3, 2 da 4 e 1 da 5, con
catene fino a 3; nella linea di 5 il jolly è comparso nella terza cella. Un incantesimo dell'avversario
(teschi trasformati in teschi rossi) non ha prodotto differenze. Non verificati: turno extra, mosse lecite, mossa
illecita, assenza di mosse, esplosioni a catena. La coda è verificata come ingresso della caduta, non
la sua generazione.

### Caduta e coda — caduta [Letta] (`0x001aa438`), coda [Ipotesi] (`0x001a8d50`)
- Ogni colonna si compatta verso la riga 8; se la riga 0 è libera e la colonna ha meno di 8 gemme, vi
  entra `coda[x*8+7]` e la coda della colonna avanza.
- A tabellone fermo la coda (64 gemme) è rigenerata per intero, quindi si consumano 64 estrazioni (più
  quelle dei jolly) anche se ne sono entrate poche. Le 2816 gemme catturate sono 44 x 64.

### Scambio (`0x001a8dd8`, `0x0015c7b8`)
- [Letta] `0x001ad768` scambia le due celle. [Ipotesi] lo scambio è lecito se poi esiste una linea.
- [Ipotesi] mossa illecita: animazione di andata e ritorno e, se il flag `+0x38b` è attivo, penalità.
- [Ipotesi] senza mosse possibili (`0x0015e018`) si azzera il mana di tutti e il tabellone viene rifatto.
- [Ipotesi] `0x001a92d8` carica una riga del tabellone da una stringa (lettere `G R Y B S O X *`, `2`-`8`).

## Parte 3: premi — [Letta] nel decompilato, verificata in parte
### Bersaglio (`0x00165238`, `0x001652a8`)
Mana, oro ed esperienza vanno al personaggio di turno; i teschi al primo avversario vivo. Record dei
giocatori da `0xa8` byte: `+0x00` personaggio, `+0x0c` squadra, `+0x12` vivo. Turno: singleton a
`0x002f5d78`; `+idx*4` ordine, `+0x24` corrente, `+0x2e` turno extra.

### Personaggio (`cCharacter`)
`+0x34` 7 abilità, `+0x58` esperienza, `+0x5c` vita, `+0x60` mana[4], `+0x70` massimi, `+0x80` oro.

### Per ogni linea (`0x001ac2d8`, `0x001acd38`)
- Ordine: i quattro mana, oro, esperienza, teschi, teschi rossi.
- Mana e teschi: se il flag `+0x386` è attivo, `(int)(fattore * quantità + 0,99)` con fattore
  `1 + curva_bonus(abilità)/100` (abilità del tipo; per i teschi la 4). Nessun bonus a oro ed esperienza.
- Mana limitato al massimo, oro ed esperienza a 99999, vita non sotto 0. Valori modificabili dagli
  script (`vf09`, tipi `0x0b`-`0x10`).
- Poi, per ogni tipo premiato: turno extra se `1d100 < curva_probabilità(abilità) * 0,25` (flag `+0x385`);
  jolly se la linea è sotto 5 e `1d100 < curva * 0,125` (flag `+0x384`), nella cella `lunghezza/2` se
  vuota. Dado a `+0x39c`.
- Curve: `0x001a5040` (probabilità), `0x001a5168` (bonus).
- Gemme distrutte da un'esplosione: premiate una per una, senza bonus né tiri.
- Non ricostruiti: modalità 5 e 6, modificatori degli script, premio della quinta risoluzione
  consecutiva (`0x001ab6d8`).

### Verifica in gioco — 2026-12-05
`pcsx2_trace_board.py --steps`: 31 passi, 17 confronti di griglia (tutti uguali) e 17 di vita, mana, oro
ed esperienza dei due combattenti.
- 15 coincidono; per riuscirci il bonus ai jolly va calcolato come `curva_bonus(abilità 5)`.
- 2 differiscono di +2 mana di fuoco per l'avversario: ha l'oggetto `ISPC` (letto da `+0x88`), il cui
  `OnGiveDamage` dà 2 mana di fuoco a chi infligge almeno 5 danni. In entrambi i casi il danno era 6.
  I valori coincidono quindi in tutti i casi, contando lo script che il codice non esegue.
- L'eroe non aveva oggetti.
- Non verificati: probabilità di turno extra e jolly, limiti (99999, vita a 0), premi da esplosioni.

### Script che modificano i valori — [Letta]
`cCharacter::vf09` (`0x00186348`) agisce solo nelle modalità 1, 3 e 4. Ordine: effetti di stato, oggetti
negli slot 0-3 (`0x00199948`), poi uno script globale per i tipi 1-4, 9 e 10; per le abilità (5) si
aggiunge `record + 0x68 + indice*4`.

| Tipo | Script | Stringa |
|---|---|---|
| 5 | `OnQuerySkill` | `0x002e3c00` |
| `0x0b` | `OnReceiveDamage` | `0x002e3c10` |
| `0x0c` | `OnGiveDamage` | `0x002e3bb8` |
| `0x0d` | `OnReceiveMana` | `0x002e3c30` |
| `0x0f` | `OnReceiveXP` | `0x002e3c40` |
| `0x10` | `OnReceiveGold` | `0x002e3c20` |
| `0x12` | `OnQueryResistance` | `0x002e3be8` |

- Un tipo già in esecuzione non viene richiamato.
- `ADD_MANA_FIRE` (`0x001bce78`) passa da `OnReceiveMana` e poi limita al massimo.
- Il codice riceve i gestori dal chiamante: gli script Lua non vengono eseguiti. Non ricostruiti:
  bonus `+0x68` del record, resistenze, selezione dei gestori attivi (lo script globale è nella sezione dedicata).
- Con `ISPC` fornito al confronto (`replay_board FILE 1:ISPC`) la partita registrata coincide.

### Esecuzione degli script (D-010)
`decomp/ScriptHost.*` esegue gli script con Lua 5.0.2 e crea i gestori. Si usano i sorgenti decompilati
in `analysis/lua_src`: il bytecode originale ha `size_t` di 4 byte e un host a 64 bit non lo carica.
- Si caricano tutti i file di `Items` (160), `StatusEffects` (17), `Runes` e `Companions`.
- Funzioni di gioco fornite: mana (`ADD_`, `SUBTRACT_`, `SET_`, `GET_`, `GET_MAX_`), vita, vita massima,
  esperienza, oro, livello, abilità, dadi, turno (`EXTRA_TURN`, `MISS_TURNS`, `IS_GAME_OVER`) e tabellone
  (`GET_GEM`, `SET_GEM`, `DESTROY_GEM`). Grafica, suono e testi sono ignorati ([Ipotesi] dai nomi, salvo
  `ADD_EFFECT_TO_*`).
- Coprono, per le chiamate presenti nel testo, 111 dei 121 oggetti e 6 dei 10 effetti che modificano
  valori. Mancano: effetti di stato, abilità e resistenze temporanee, `GET_CHARACTER_ID`, rune.
- Nessuna di queste funzioni è verificata in gioco.

### Funzioni chiamate dagli script — [Letta]
| Funzione | Indirizzo | Regola |
|---|---|---|
| `ADD_LIFE` / `ADD_MAX_LIFE` | `0x001bc968` / `0x001bd0d8` | vita fino a `+0x50`; massima senza limiti |
| `SUBTRACT_LIFE` | `0x001c2670` | (bersaglio, quantità, origine): `OnReceiveDamage`, non sotto 0 |
| `GET_LEVEL` | `0x001bf630` | `+0x54` |
| `SET_MANA_*` | `0x001c1cc0` | limitato al massimo |
| `ADD_XP` / `ADD_GOLD` | `0x001be300` / `0x001bc820` | modificatore, limite 99999 |
| `EXTRA_TURN` / `MISS_TURNS` | `0x001be830` / `0x001c1260` | turno `+0x2e` / `+0x10 + indice*4` |
| `GET_RANDOM_SYNC` | `0x001c0040` | stesso dado di `PERCENTILE_CHANCE_SYNC` |
| `DESTROY_GEM` | `0x001be6f8`, `0x001a95a8` | linea di una cella: premi, bonus ed esplosioni |

- Il dado di `PERCENTILE_CHANCE_SYNC` è un terzo `cDice` ([Letta] `0x001c13c8`).
- Con lo script originale di `ISPC` la partita registrata coincide (19 premi su 19).

## Codice (parte 3)
`decomp/BoardRewards.*`.

## Dimensione del lavoro
La zona va da circa `0x001a7260` a `0x001ae000`. La logica è mescolata con animazione, suono e
interfaccia, soprattutto in `0x001aa6f8` e `0x001ac2d8`.

| Parte | Contenuto | Difficoltà stimata |
|---|---|---|
| 1 | griglia, compatibilità, linee, effetti, gemme casuali | bassa: funzioni quasi pure |
| 2 | scambio, mossa illecita, caduta, reazioni a catena | media |
| 3 | premi, turni extra, danni, esplosioni | alta: dipende da personaggi ed effetti |

## Verifica in gioco — 2026-12-05
Una sessione di gioco in battaglia con `tools/pcsx2_trace_board.py` (breakpoint a `0x001ac0b8`,
`0x001a861c`, `0x001a8480`, `0x001a86b0`), eventi ricalcolati con `tests/replay_board.cpp`. La
registrazione resta in `analysis/`, non versionata.

| Controllo | Campioni | Esito |
|---|---|---|
| griglia letta in memoria uguale allo schermo | 1 griglia | [Verificato] |
| linee riconosciute dal gioco: lunghezza e contatori | 157 linee distinte | [Verificato], nessuna differenza |
| valore a 16 bit del generatore → faccia estratta | 2882 | [Verificato], nessuna differenza |
| estrazione → gemma in arrivo | 2816 | [Verificato], nessuna incoerenza |

Limiti:
- le linee osservate sono lunghe 3 o 4; una sola contiene teschi rossi; lunghezze 5-8 non viste;
- controllate solo le linee accettate dal gioco, non i casi che il gioco scarta;
- per le facce il numero di lati non è stato catturato: accettato uno fra 99, 101 e 102;
- il valore a 16 bit è stato ricavato dallo stato in memoria: verifica la tempratura MT, non la
  ricorrenza né la semina;
- soglie del moltiplicatore dei jolly (`0x001a84f0`), riempimento iniziale senza terne e modalità 5
  non verificati;
- nelle 11 linee con jolly il moltiplicatore del gioco supera il prodotto base, come atteso dal bonus.
  I valori sono compatibili con due percentuali diverse (circa 1-25 e 34-50), [Ipotesi] eroe e
  avversario; la statistica non è stata letta.

## Da chiarire
- `cDice`: generatore di riserva senza stato MT e percorso di semina usato davvero. Per riprodurre una
  partita va letto lo stato MT dalla memoria.
- Arrotondamento in virgola mobile del bonus ai jolly sulla FPU PS2.
- Parte 2: dove si controlla l'adiacenza dello scambio; flag `+0x389` e `+0x38b`.
- Uso dell'intelligenza artificiale (`cAIManager`) sulle stesse funzioni.

## Codice (parte 1)
`decomp/cDice.*`, `decomp/cGridManager.*`; test `tests/test_board.cpp`. Non sono ricostruite le
sostituzioni da script delle gemme casuali (`0x001bb468`) né il riempimento della coda (`0x001a8d50`).
Stato: `Compatible`, `MatchLine` (senza bonus), `cDice::Face` e le soglie di `RandomIncomingGem` sono
[Verificata] nei limiti detti sopra; il resto [Letta].

## Effetti di stato, abilità temporanee e resistenze

Sorgenti: `decomp/StatusEffects.cpp`, `decomp/ScriptHost.cpp`. Analisi statica; ciò che è stato
osservato nel gioco è indicato in "Verifica in gioco", il resto **non è verificato in esecuzione**.

### Dati
- [Verificato sul codice] Record del giocatore (0xa8 byte): `+0x14` incantesimi consentiti; vettore degli
  effetti `+0x58`/`+0x5c`, voci di 8 byte (indice della definizione, durata); `+0x68` bonus temporanei
  alle 7 abilità; `+0x94` resistenze temporanee ai 4 elementi.
- [Verificato sul codice] `cStatusEffectManager`: definizioni di 0x24 byte (`0x001837b8`), caricate da
  `Assets\StatusEffects\*.xml` (`0x001838c8`). Primo campo il codice, `+0x18` durata, `+0x1c` copie massime.
- [Verificato sui file] 17 definizioni (XML binario, stringhe UTF-16LE): codice, `duration`, `stack`,
  tabella Lua. Le costanti sono in `Assets/Scripts/StandardConstants.lua`, che dà anche l'ordine delle
  abilità: Terra, Fuoco, Aria, Acqua, Battaglia, Astuzia, Morale.

### Regole
- Aggiunta (`0x001647f0`): durata della definizione. Raggiunte le copie massime non se ne aggiungono;
  la copia con durata minore, se minore di quella nuova, viene rinnovata.
- Inizio turno (`0x00164318`): incantesimi riabilitati; ogni durata positiva scende di 1 (`0x001a0f50`)
  e a 0 l'effetto è tolto; durata zero o negativa = permanente; poi evento 4 (`OnStartTurn`).
  La stessa funzione decrementa i valori positivi del vettore `+0x48` dell'altro record
  ([Da chiarire]: non ricostruito).
- Gestori: prima quelli degli effetti, poi quelli degli oggetti (`0x00186348`).
- `ADD_TEMP_SKILL` (`0x001bd2f8`): totale limitato a 999. Per le abilità di mana il massimo è
  `25 + (abilità+1)/2` più l'eccedenza precedente, e il mana è tagliato al nuovo massimo. Se cambia il
  Morale, vita e vita massima seguono la differenza di `morale*3/2`.
- Resistenza (tipo 0x12): modificatori + `+0x94` + `Morale/20`.
- Linee da 4 e 5 (flag `+0x389`): eventi 9/10 e turno extra precedono i premi (`0x001ac2d8`).
  Il turno extra (`0x00184708`) notifica l'evento 8; il tiro casuale lo fa solo se `+0x2e` è ancora 0.
- Con `+0x384` o `+0x385` spenti il rispettivo dado non viene tirato; `+0x386` spegne i moltiplicatori.

### Limiti della ricostruzione
- `SET_STATUS_EFFECT_DURATION` con indice inesistente è un errore (l'originale non controlla).
- [Ipotesi] `GET_ENEMY` è ricostruito per due sole squadre.
- Non collegati: effetti permanenti. Incantesimi (blocco, costo, tempi di attesa) in `docs/analysis/spells.md`; penalità di mossa illecita e rune ricostruite più avanti.

### Verifica in gioco (2026-12-05)
Registrazione con `tools/pcsx2_trace_effects.py` (`analysis/board_effects.txt`, non versionata):
224 risoluzioni, due effetti applicati.

- [Verificato] `EFEA` sull'avversario ed `EFAV` sull'eroe, aggiunti con durata 9 (non quella della
  definizione): le durate scendono di 1 all'inizio del turno di chi li ha e a 0 l'effetto sparisce.
- Gli incantesimi usano `ADD_STATUS_EFFECT_AND_DURATION` (`0x001bd828`), aggiunta dopo la prova.
- [Verificato] Due jolly casuali comparsi al centro di linee da 3 (passi 149 e 182): sono le uniche
  griglie diverse dal previsto su 123.

Seconda registrazione (`analysis/board_effects2.txt`), con oggetti letti dalla memoria: eroe `IIMH`,
`ILEA`, `IEBW`, `IMSH` (livello 30), avversario `ISPC`. Gli oggetti dedotti dalla prima (`IGIM`, `IGTA`,
`IMAR`) erano **sbagliati**, tranne il comportamento di `IMSH`.

- [Verificato] Mana, oro ed esperienza uguali in tutti i 138 confronti; vita uguale in 129.
- Le 9 differenze di vita sono compatibili con i tiri casuali non sincronizzati: `IIMH` (passi 23, 39,
  231), `Favored` (54, 76), `ILEA` (146, 159, 170, 184).
- [Verificato] `IEBW`: bonus `1 + livello/8` (serve il livello, ora registrato).
- [Verificato] `EFEA` (copie massime 1) rilanciato mentre era attivo: resta una copia e la durata passa
  da 6 a 7 e da 5 a 7. Non osservato il caso di una nuova durata più breve di quella attiva.
- Griglie: 136 su 138 uguali. Al passo 162 un jolly casuale. [Da chiarire] Al passo 23 è comparso un jolly,
  ma la colonna differisce anche in altre gemme.

Non verificati: effetti permanenti, `OnStartTurn`, abilità e resistenze temporanee, effetto
di `Fear` sui valori, indicatori spenti dagli script.

### Terza registrazione, con i tiri del dado degli script (2026-12-06)
`tools/pcsx2_trace_effects.py` registra ora anche i tiri di `PERCENTILE_CHANCE_SYNC` (ritorno `0x001c13ec`)
e `GET_RANDOM_SYNC` (`0x001c00cc`): righe `Y valore_a_16_bit risultato`. Il dado è un `cDice` a `+4`
dell'oggetto puntato da `gp-0x7178` (`0x001b2958`). Il replay li inserisce con `cDice::Force` (aggiunta
di verifica, non presente nell'originale).

- [Verificato] Battaglia breve (`analysis/board_effects3.txt`, 66 risoluzioni, 14 tiri in 4 passi): premi
  uguali in 38 confronti su 38, griglie uguali, nessun passo con tiri insufficienti.
- [Verificato] La conversione del tiro è corretta: valore 49909 con 100 facce dà 77, come nel gioco.
- **Difetto trovato e corretto:** `IS_GAME_OVER` restituiva il numero 0, che in Lua 5.0 è "vero", quindi
  `if not IS_GAME_OVER()` non scattava mai e `Favored` non curava. L'originale restituisce un booleano
  (`0x001c0ec8` con `0x0024aee0`, tipo 1). Le differenze di vita attribuite prima a `Favored` erano in
  parte questo difetto.
- Copertura debole: pochi tiri e un solo effetto; `IIMH` e `ILEA` non sono stati sollecitati.

Quarta registrazione (`analysis/board_effects4.txt`, battaglia lunga, stessi oggetti):
- [Verificato] 155 risoluzioni, 85 confronti dei premi **tutti uguali** (vita compresa) con 36 tiri
  riprodotti in 11 passi, nessun passo con tiri insufficienti.
- Griglie: 83 su 85 uguali; nelle due diverse (passi 68 e 131) il gioco mostra jolly che il replay non
  prevede, compatibili con il jolly casuale ([Ipotesi]: non verificato il valore del tiro).
- Non coperti da questa registrazione: più copie e `OnStartTurn` (verificati poi con l'iniezione), effetti permanenti.

### Effetti iniettati: veleno e malattia (2026-12-06)
Nessuna fonte del giocatore applicava effetti con `OnStartTurn`, quindi `tools/pcsx2_trace_effects.py
--inject` fa eseguire al gioco la propria funzione di aggiunta (`0x001647f0`, durata `-1` = definizione)
all'inizio di una risoluzione, con ritorno a `0x001835c8` (mai raggiunto altrimenti) e ripristino dei
registri. Applicati all'eroe: 3 `EPOI` + 1 `EDIS` dopo 2 passi, altre 2 `EPOI` dopo 25
(`analysis/board_effects5.txt`, 73 risoluzioni).

- [Verificato] Durata iniziale 6 (definizione), -1 a ogni inizio turno dell'eroe, rimozione a 0.
- [Verificato] `EPOI`: -1 vita per copia a ogni inizio turno (3 copie: -3; 4 copie: -4; 2 copie: -2).
- [Verificato] `EDIS`: -1 a ciascuno dei quattro mana a ogni inizio turno.
- [Verificato] Copie massime 4: con 3 copie la prima aggiunta è accodata; con 4 la seconda **non**
  aggiunge ma rinnova la copia più breve (la prima fra pari), che torna a 6.
- Il gioco continua a funzionare dopo l'iniezione: i registri vengono ripristinati.
- Replay: 44 premi su 45 uguali, 43 griglie su 44. [Da chiarire] al passo 34 l'eroe ha 100 punti
  esperienza in più del previsto; al passo 25 una griglia con 6 celle diverse.

### Punti aperti chiariti (2026-12-06)
**Passo 34 di `board_effects5.txt`: +100 XP all'eroe.** [Verificato] È il premio della quinta risoluzione
consecutiva (`0x001ab6d8`): il contatore `+0x3ac` aumenta a ogni risoluzione con linee (`0x001ab550`) e si
azzera quando non ce ne sono più (`0x001ab308`). Alla quinta il giocatore di turno riceve 100 XP, modificati
da `OnReceiveXP` (tipo `0x0f`) e limitati a 99999 (`ApplyConsecutiveBonus`). Il campo `+0x10` del record
deve essere diverso da 0: l'eroe lo riceve, il mostro no (passo 230 di `board_effects2.txt`: esperienza
invariata). [Da chiarire] il flag globale `0x002f90a2`, assunto attivo, e le alternative a flag spento.
Con la regola, i premi di `board_effects5.txt` coincidono in 44 confronti su 44.

**Passo 25: griglia con 6 celle diverse.** [Verificato] Era un jolly casuale al centro (cella
`lunghezza/2`) di una linea di 3 teschi; il replay non lo piazzava perché dipende dal dado di probabilità
(`+0x39c`). `tools/pcsx2_trace_effects.py` registra ora i tiri di quel dado (righe `C`, ritorni
`0x001ad244` e `0x001ad338`); `cGridManager::PlaceChanceWildcard` piazza il jolly e il replay usa i tiri
registrati.

Verifica con `board_effects6.txt` (31 risoluzioni, 38 tiri): **premi 16 su 16, griglie 16 su 16, consumo
dei tiri di probabilità esatto in tutti i 16 passi**, grazie a due regole ricavate dal codice (`0x001ac2d8`)
e confermate dai dati:

- [Verificato] `0x001ac2d8` non ha un ciclo sui tipi: chiama `0x001acd38` una volta per ciascuna delle 10 voci
  di `totals`, nell'ordine 0, 1, 2, 3, 5, 6, 4, 7, 8, 9. Per ogni voce con totale maggiore di 0 la funzione
  tira il dado di probabilità due volte (turno extra se l'indicatore `+0x385` è attivo; jolly se `+0x384` è
  attivo e la linea è sotto 5). Per le voci 7, 8 e 9 (teschio rosso, gemme 16 e 17) le soglie sono 0: i tiri
  sono consumati ma non riescono mai. Per questo una linea con un teschio rosso consuma 4 tiri invece di 2.
  Durante l'esplosione dei teschi rossi gli indicatori `+0x384..+0x386` sono azzerati (e poi ripristinati),
  quindi le gemme esplose non tirano.
- [Verificato] Ogni linea svuota per prima le proprie celle (`0x001a97a8`) e solo dopo piazza il jolly. Con
  linee sovrapposte (passo 30: righe 3-6 e 5-7) il jolly casuale della prima è cancellato dalla seconda
  (`cGridManager::ClearMatchCells`). Il jolly delle linee da 5 è piazzato dopo la pulizia e non va cancellato.

### Passaggio del turno (2026-12-06, analisi statica)

Singleton dei turni (`0x00183e18`, 0x4c byte, puntatore in gp). Ricostruito in `decomp/TurnOrder.{hpp,cpp}`
(il nome della classe originale non è noto). Campi [Letto]: `+0x00` ordine (indice di giocatore per posizione),
`+0x10` turni da saltare per giocatore, `+0x20` numero di posizioni, `+0x24` posizione corrente, `+0x28`
round (aumenta quando la posizione torna a 0), `+0x2c`, `+0x2d` partita finita, `+0x2e` turno extra.

- [Letto] Inizio (`0x00183e90`): comincia il giocatore con abilità 5 più alta (`0x001868e0`), poi più esperienza
  (`+0x58`), poi più oro (`+0x80`), a parità completa il primo; gli altri seguono in sequenza circolare. Nelle
  modalità 2, 5 e 6 (`+0x1c` del record di modalità) c'è un solo giocatore [Da chiarire il significato].
- [Letto] Fine turno (`0x00184098`): al primo richiamo dopo il reset (`0x00184070`) imposta solo il round a 1.
  Poi segna i morti (`0x00184278`: vivo con vita sotto 1) e, se qualcuno è morto, controlla la fine partita
  (`0x00184350`). Se è attivo il turno extra lo azzera e **termina senza avviare un nuovo turno**: gli effetti
  non scadono e `OnStartTurn` non viene chiamato. Altrimenti avanza la posizione, scavalca chi ha turni da
  saltare (ne toglie uno a ciascuno), avvia il turno del nuovo giocatore (`0x00164318`: scadenza effetti e
  `OnStartTurn`, già ricostruiti), ripete i controlli dei morti (il veleno può uccidere) e, se il nuovo
  giocatore ha ancora turni da saltare (impostati dagli script durante l'avvio), ne toglie uno e richiama se stesso.
- [Letto] Fine partita (`0x00184350`, salvo `DAT_002ff9ba` diverso da 0): finisce quando tutti i vivi hanno la
  stessa squadra (`+0xc`), anche se non resta nessuno. `+0x2c` è 1 se il primo vivo è l'eroe (primo con
  `+0x10` e `+0x11` diversi da 0) [Ipotesi sul significato: vittoria]. Poi applica ricompense e messaggi (non ricostruiti).
- [Verificato] Sulle 7 registrazioni (284 cambi di turno, 2 giocatori): primo giocatore e ogni cambio coincidono; mai
  un cambio con il turno extra attivo. Turni da saltare, morti e fine partita sono provati solo da test unitari
  scritti dal codice: [Ipotesi] che il comportamento in gioco coincida finché non si registra un caso reale.
- Non ricostruiti: `0x00184798` (solo presentazione), ricompense a fine partita (`0x001594d0`, `0x00164ef0`),
  `DAT_002f7518` letto da `0x00184658`.

### Script globale di battaglia (2026-12-06, analisi statica)

È la parte finale di `cCharacter::vf09` (`0x00186348`): dopo effetti e oggetti, per i tipi 1, 2, 3, 4, 9 e 10 chiama
una funzione Lua scelta da otto stringhe globali a `0x002fa190..0x002fa1ac`.

- [Letto] Le stringhe sono impostate da `QUEST_BATTLE_CUSTOM` (`0x001c7320`): `(codice, int, int, tabella, OnStartTurn,
  OnStartBattle, gemma, OnVictory, OnDefeat, OnMatch4, OnMatch5)`, con le funzioni nell'ordine `+0x194, +0x198, +0x19c,
  +0x1a0, +0x1a4, +0x1a8, +0x1ac` (la tabella è a `+0x190`). `0x00169040`, `0x00169920`, `0x0016a060`, `0x0016a640`
  e `0x0016b5b0` le azzerano (inizio partita, caricamento).
- [Letto] Nome vuoto = evento saltato. Gli esecutori (`0x001bb058` e simili) richiedono `DAT_002f750c == 1`, cercano la
  tabella globale (se manca segnalano un errore, se manca la funzione non fanno nulla) e chiamano `funzione(personaggio)`
  oppure `(personaggio, turno)` per `OnStartTurn`. Valore restituito ignorato.
- [Letto] Funzione per le gemme (`0x001bb468`): le due estrazioni di gemme (`0x001a8408` riempimento iniziale, argomento 1;
  `0x001a8570` gemme in arrivo, argomento 0) la chiamano per prima; un risultato maggiore o uguale a 0 è la gemma e il
  dado del tabellone non viene consumato; -1 (nessuna funzione) ripiega sul dado; un risultato non numerico dà errore e 0.
- [Verificato] Gli unici usi nei dati sono i quest tutorial `Q0T1` (turno, inizio battaglia, gemma `GET_RANDOM_SYNC(1, 7)`)
  e `Q0T2` (turno, inizio battaglia, `Match4`, `Match5`). `T1_StartTurn`/`T2_StartTurn` al turno 1 dell'eroe spengono
  gli indicatori del tabellone (`SET_*_ENABLED`, `SET_45_PATTERN_ENABLED`) e dispongono la griglia con
  `TUTORIAL_GAME_SET_GEMS`; poi guidano il giocatore con `TUTORIAL_OPPTUTE_*`.
- [Letto] `SET_45_PATTERN_ENABLED` (`0x001c1500`) imposta `+0x389`: spento, le linee da 4 e 5 non danno eventi
  `OnMatch4`/`OnMatch5`, turno extra né la gemma al centro. Ricostruito in `RewardFlags::long_lines`.
- Codice: `ScriptHost::SetBattleScript` (equivalente delle stringhe), `SetBattleScriptHooks`, `SetGemSource`. Prova:
  `tests/test_board.cpp` e `build/check_tutorial.exe` (script originali): `T1_StartBattle` senza errori, `T1_Gem` dà
  gemme da 1 a 7, `T1_StartTurn` spegne i cinque indicatori e poi si ferma su `TUTORIAL_GAME_SET_GEMS`.
- [Ipotesi] Le lettere di `TUTORIAL_GAME_SET_GEMS` (`R G B Y O S *`) corrispondono a mana rosso, verde, blu, giallo, oro,
  teschi e casuale; non letto. Non ricostruiti: tutte le funzioni `TUTORIAL_*`, `GET_NUM_SPELLS`, `IS_SPELL_CASTABLE`,
  `BufferLocalGemTable` e l'avvio della battaglia (`QUEST_BATTLE_CUSTOM` come comando). Non verificato in gioco: il
  tutorial non è stato registrato; l'indicatore `+0x389` non è nelle righe `F` del tracciatore (assunto attivo).

### Primo turno e lezioni (2026-12-08)
- [Letto] `0x00183e90` sceglie chi inizia; `0x00184070` azzera posizione e contatore (+0x24, +0x28) e chiama l'inizio
  turno con il numero 0; la risoluzione del tabellone iniziale (`0x00184098` con contatore 0) lo porta a 1 senza passare
  il turno. `BattleLoop::Start` non azzerava il contatore e faceva iniziare l'altro giocatore: corretto.
- `QuestRequest::script` porta alla battaglia le funzioni di `QUEST_BATTLE_CUSTOM`; `play_battle --quest Q0T1|Q0T2` mostra i
  suggerimenti.
- [Verificato in gioco] (2026-12-13) La lezione di `Q0T1` compare al primo turno dell'eroe anche quando inizia lui;
  vedi `port_differences.md`, quarto giro.

### Penalità di mossa illecita (2026-12-06)
Codice: `ApplyIllegalMovePenalty` in `decomp/BoardRewards.{hpp,cpp}`; controllo nel replay (`tests/replay_board.cpp`).

- [Letto] `FUN_001a8dd8` (`0x001a8dd8`, 1220 byte) è la funzione di scambio. `FUN_0015c7b8` (ricerca di una mossa
  che formi linee sulla griglia con lo scambio applicato) decide: se non ce n'è, lo scambio è illecito, suona
  `snd_illegal` e, se l'indicatore `+0x38b` è attivo (`SET_ILLEGAL_MOVE_DAMAGE_ENABLED`), suona `snd_damage` e infligge
  5 danni (costante `5` passata al vf `+0x44` del personaggio, `cCharacter::vf08` `0x001867f0`) al personaggio del
  giocatore di turno. Il testo mostrato è `-%d` con il valore restituito, più la scritta `[ILLEGALMOVE]`. Con il
  gioco senza indicatore resta solo il suono. Aiuti `Help`/`IllegalMove0`/`IllegalMove1` se `0x002f90a2` è attivo.
- [Letto] `vf08` chiama `OnGiveDamage` (tipo `0x0c`) e il suo risultato, passato a `0x00186e48`, `OnReceiveDamage`
  (tipo `0x0b`); la vita cala del valore finale, senza scendere sotto 0.
- [Letto] Il runner di `OnGiveDamage` (`0x001b65d0`) restituisce il danno invariato se sorgente e bersaglio coincidono;
  quello di `OnReceiveDamage` (`0x001b7380`) non ha questo controllo. Quindi nella penalità agiscono solo i
  `OnReceiveDamage`. Il controllo è ora in `RunHooks` (vale anche per ogni altro caso di sorgente = bersaglio).
- [Verificato] Registrazione `analysis/board_illegal.txt` (non versionata, 9 scambi, 3 illeciti, eroe con `IIMH`,
  `ILEA`, `IEBW`, `IMSH`): vita 41→40 con tiri 3 e 84 (`IIMH` scatta, danno 1), 40→39 con 19 e 32, 39→34 con 74 e 54
  (nessun oggetto scatta: danno 5 pieno, e `IEBW` non lo aumenta). Il replay riproduce le tre penalità (vita e
  consumo dei due tiri esatti); i 6 scambi leciti non cambiano la vita e non consumano tiri.
- [Verificato] Dopo un tentativo illecito il turno passa all'avversario (osservato dall'utente e confermato dalla
  registrazione, vedi "Fine della risoluzione"). La penalità è applicata prima, al giocatore che aveva il turno.
- [Da chiarire] I tentativi illeciti dell'utente sono almeno 4, la registrazione ne contiene 3: il primo avvenne
  quando il tracciatore si era bloccato (errore sul registro `a4`) ed è fuori dal file [Ipotesi]. Penalità del
  mostro non osservata: dal codice colpirebbe il giocatore di turno, ma la ricerca di mosse del mostro dovrebbe
  evitare le mosse illecite [Ipotesi].

### Fine della risoluzione e passaggio del turno dopo lo scambio (2026-12-06)
Codice: `FinishResolution` e `BoardState` in `decomp/TurnOrder.{hpp,cpp}`.

- [Letto] Macchina a stati della griglia: `+0x348` di `cGridManager`, smistata da `FUN_001a9cc0` (`0x001a9cc0`):
  2 → `0x001aa438` (scambio e caduta), 1 → `0x001aa6f8` (linee e premi), 5 → `0x001aa1d8` (mossa del mostro),
  6 e 7 → `0x001a9e78`. Altri valori scritti: 3 e 4 (attesa della mossa), 8 (fine, modalità 4).
- [Letto] `0x001a92a0` (fine di `0x001a8dd8`, per lo scambio lecito come per l'illecito) imposta lo stato 2.
  Quando la caduta finisce `0x001aa438` passa allo stato 1 (rigenera le gemme in arrivo se `+0x387`). In 1,
  se non ci sono linee, si esegue la coda: **è l'unico chiamante di `0x00184098`** (`FUN_00184098` ha un solo
  riferimento). Quindi lo scambio illecito, che non forma linee, chiude il turno come ogni altra risoluzione senza
  nuove linee.
- [Letto] La coda (modalità diversa da 4): `0x001ab608` controlla se esiste una mossa (`0x001abaa0` legge `+0x28`
  dell'oggetto di `0x0015c290`, aggiornato da `0x0015e018`). Senza mosse: modalità 2 → `CheckGameOver`, altre →
  stato 6 (rimescola), il turno non passa. Con mosse: `0x00184098`, poi stato in base al nuovo giocatore:
  con il controllo (`0x00184658`: flag `+0x10` del record o `DAT_002f7518`) stato 3 se `+0x11` è acceso, 4 se no
  (`0x001846b0`); senza controllo stato 5 (mostro), ma resta 1 se `+0x388` è spento. Il turno extra è già gestito in
  `0x00184098`: il flag si azzera e il turno resta allo stesso giocatore (stato 3 o 4).
- [Letto] `+0x388` e gli altri indicatori `+0x384..+0x38b`: il reset (`0x001a8840`) e `TUTORIAL_GAME_PLAY`
  (`0x001c38a0`) li accendono; li spengono i setup delle modalità 2 (cattura, `0x00169040` e `0x00169920`), 6
  (`0x0016a060`) e 5 (`0x0016a640`): tutti e quattro i setup spengono `+0x388`, la cattura anche gli altri.
  [Correzione] In una versione precedente avevo scritto che il reset li azzera e che `+0x388` spento riguardasse i
  tutorial: è il contrario. Spento = mini-giochi a un giocatore (nessuna mossa del mostro) [Ipotesi sul significato].
- [Letto] `0x001ab6d8` (a ogni risoluzione con linee): contatore `+0x3ac`; alla quinta consecutiva +100 XP all'eroe
  (già ricostruito) e messaggio di aiuto con `0x002f90a2`.
- [Verificato] Registrazione `board_illegal.txt`: 9 scambi e 9 cambi di turno (nessuno diverso dal modello); gli
  scambi si alternano (risoluzione del giocatore 1, poi del 0) e dopo ogni penalità dell'eroe la risoluzione
  seguente è quella del mostro. La modalità 4 (contatore di mosse `+0x354`, flag `+0x35c` acceso da uno scambio
  illecito in `0x001a8dd8`) non è ricostruita [Da chiarire].
- Non verificato in gioco: stati 3/4 distinti e `+0x388`.

### Modalità 4 della griglia (2026-12-06, analisi statica)
Codice: `TutorialMoves`, `FinishTutorialResolution` in `decomp/TurnOrder.{hpp,cpp}`.

- [Letto] Il record di setup (`0x00165ab8`, 0x7c byte, classe `cGameSetupManager`) ha `+0` tipo di partita e `+0x1c`
  modalità. Valori di `+0x1c` ([Letto] dai lettori): 1 battaglia (sfondo `Backdrop_Battle`; letta nel gioco, valore 1
  in una battaglia di missione), 2 cattura (`Backdrop_Capture`), 5 gioco degli oggetti (`Rules/ItemGame`), 6 gioco
  degli incantesimi (`Rules/SpellGame`), 4 battaglia dei tutorial (stesso sfondo della 1), 3 [Da chiarire] (ganci
  degli oggetti come in 1 e 4). Il caricatore generale (`0x00166268`) scrive 1 per tutti i tipi; 2, 5 e 6 sono
  scritti dai rispettivi setup.
- [Letto] Effetti della modalità 4: i gestori di `cCharacter::vf09` e `cHero::vf09` agiscono nelle modalità 1, 3 e 4;
  `0x001a8dd8` accende `+0x35c` a ogni scambio illecito; `0x001aa6f8` (coda, senza altre linee) usa un contatore:
  se `+0x35c` è acceso lo spegne e va allo stato 3 senza consumare la mossa, altrimenti decrementa `+0x354` e, sotto 1,
  va allo stato 8 e chiama la funzione a `0x0032e024` con il nome in `+0x358` (stringa vuota se nulla). Il passaggio del
  turno (`0x00184098`) non viene chiamato. `0x0010f2c0` e `0x001dece0` (interfaccia) distinguono la modalità 4.
- [Letto] `TUTORIAL_GAME_RUN(mosse, nome)` (`0x001c36e8`): `+0x354` = mosse, `+0x35c` = 0, `+0x358` = nome, stato 3.
  `TUTORIAL_GAME_PLAY` (`0x001c38a0`): accende gli indicatori `+0x384..+0x38a`, contatore 9999, flag a 0, stato 1,
  modalità 1, poi ridisegna. `TUTORIAL_GAME_OPEN` (`0x001c36c0`) scrive 9 nel tipo di partita; `ADD_HERO` e `ADD_MONSTER`
  riempiono eroe e mostro del setup (`0x0016b068`, `0x0016b538`).
- [Verificato per assenza] Nessuno dei 537 script del disco chiama `TUTORIAL_GAME_RUN`, `OPEN`, `ADD_HERO`,
  `ADD_MONSTER` o `PLAY` (`Q0T1` e `Q0T2` usano solo `TUTORIAL_GAME_SET_GEMS`) e nessuna istruzione dell'eseguibile
  scrive 4 nel campo `+0x1c` del record di setup (le due scritture del valore 4 in un campo `+0x1c` sono in
  `FUN_001a52a0`, un altro oggetto). La modalità 4 sembra codice non raggiunto nel gioco originale [Ipotesi: non si
  esclude un valore calcolato non visto dalla scansione].
- [Da chiarire] Con mosse rimaste la coda lascia lo stato 1: se `0x001aa6f8` si rieseguisse a ogni ciclo il contatore
  scenderebbe a ogni ciclo e non a ogni mossa. Non provato in gioco (la modalità non è raggiungibile).

### Flag globale 0x002f90a2 e campo +0x10 del record (2026-12-06, analisi statica)
- [Letto] `0x002f90a2` è in BSS (valore iniziale 0, fuori dal file) e nessuna istruzione lo scrive con un indirizzo
  visibile: lo imposta un percorso non individuato (le scansioni di `sb` diretti non ne trovano). Lettori: la quinta
  risoluzione (`0x001ab6d8`), gli aiuti di `0x001a8dd8` e `0x001ab608`, il menu di pausa (`cPauseMenu::vf11`,
  `0x0013d7a8`, `0x0013dda0`), la chat multigiocatore, `cTutorialMenu::vf07` e `0x001d4d00`/`0x0023b728`.
- [Letto] Famiglia di quattro flag letti insieme da `0x0013d7a8`: `0x002f90a2`, `0x002f8b0a`, `0x002f9eb2`,
  `0x002f93da`; con tutti spenti non c'è nessuna partita in corso. In `0x001ab6d8` (quinta risoluzione): flag
  `0x002f90a2` acceso → +100 XP all'eroe (già ricostruito); spento → con `0x002f9eb2` acceso `0x00153708` (per ogni
  cella della griglia con gemma 5, 6, 7 o 15 chiama `0x001a95a8`, [Da chiarire]), con `0x002f93da` acceso
  `0x0012d1a8` (mette una gemma 17 in una cella a caso non ancora 17).
  [Ipotesi] `0x002f90a2` = battaglia, `0x002f8b0a` = cattura (modalità 2), `0x002f9eb2` = gioco degli oggetti
  (modalità 5), `0x002f93da` = gioco degli incantesimi (modalità 6): coerente con le modalità del record di setup
  e con le gemme 17 della modalità 5.
- [Verificato in gioco] In battaglia il bonus di +100 XP alla quinta risoluzione si è visto più volte
  (`board_effects5.txt`): il flag è quindi acceso in battaglia, come assunto nel replay.
- [Letto] Campo `+0x10` del record: `0x00184658` lo legge (o `DAT_002f7518`) come "giocatore con il controllo"; lo
  usano la scelta tra `SwapGem` e `SwapGemAI`, lo stato dopo il passaggio del turno (3/4 o 5), il bonus XP e il caso
  del secondo giocatore in `0x0013a430`. [Ipotesi] In una partita fra due persone avrebbero `+0x10` entrambi;
  nella registrazione è 1 per l'eroe e 0 per il mostro. Non provato.
- Non ricostruiti: i premi della quinta risoluzione nei giochi di oggetti e incantesimi e chi scrive il flag.

### `TUTORIAL_GAME_SET_GEMS` (2026-12-06, analisi statica e prova con i dati originali)
Codice: `cGridManager::GemFromTutorialChar`, `SetTutorialRow`; binding in `decomp/ScriptHost.cpp`.

- [Letto] `luaapi_TUTORIAL_GAME_SET_GEMS` (`0x001c3948`) accetta otto stringhe; se una non lo è scrive un messaggio nel
  registro e non cambia nulla. Poi per `i` da 0 a 7 chiama `FUN_001a92d8(griglia, i, testo i+1)`.
- [Letto] `0x001a92d8` scrive la riga `y = i + 1` (la riga 0 non si tocca) con un carattere UTF-16 per colonna
  `x = 0..7` (cella a `griglia + y*8 + x*0x48`): `*` stella (6), `2`..`8` jolly ×2..×8 (8..14), `B` acqua (4), `G` terra
  (1), `O` oro (7), `R` fuoco (2), `S` teschio (5), `X` teschio rosso (15), `Y` aria (3), tutto il resto 0 (vuota).
  Conferma che i jolly 13 e 14 sono ×7 e ×8. Le lettere minuscole non valgono. Un testo più corto dà celle vuote;
  oltre la sua fine l'originale legge dati non definiti [Ipotesi].
- [Verificato] `check_tutorial` esegue `T1_StartTurn` di `Q0T1` al primo turno: le righe 1..8 della griglia
  coincidono con gli otto testi dello script (`R**BO*RS`, `*BYOBYYR`, ...), dopo che lo script ha spento i cinque
  indicatori. Non provato in gioco.
- Ancora non ricostruite le funzioni `TUTORIAL_*` dei due quest: `TUTORIAL_ACTIVE` (24 usi, `0x001c3100`; già blocca
  lo script a `Q0T1` riga 124), `TUTORIAL_OPPTUTE_SWAP` (14), `TUTORIAL_OPEN` (6), `TUTORIAL_OPPTUTE_SPELL` e
  `TUTORIAL_OPPTUTE_GEM` (2), `TUTORIAL_GLOW_WIDGET` (2).

### Funzioni di interfaccia del tutorial (2026-12-06, analisi statica e prova con i dati originali)
Codice: `ScriptHost::SetTutorialActive`, `tutorial_calls`; binding in `decomp/ScriptHost.cpp`.

- [Letto] `TUTORIAL_ACTIVE` (`0x001c3100`) restituisce il byte `+0x10` del `cTutorialManager`, un singleton di 0x2c
  byte creato alla prima richiesta da `0x001ddab8`; il costruttore (`0x001dd8a8`) lo mette a 1. Chi lo cambia è
  [Da chiarire] (58 chiamanti del singleton, non esaminati). Qui il valore di partenza è 1.
- [Letto] `TUTORIAL_OPEN` (`0x001c35c8`, apre un testo per nome), `TUTORIAL_GLOW_WIDGET` (`0x001c32b0`),
  `TUTORIAL_OPPTUTE_SWAP` (`0x001c4ef8`), `TUTORIAL_OPPTUTE_SPELL` (`0x001c4c80`) e `TUTORIAL_OPPTUTE_GEM`
  (`0x001c49c0`) aprono finestre o suggerimenti: `OPPTUTE_*` calcolano la posizione sullo schermo della cella
  (o a metà fra le due) e riempiono il popup in `0x002f9880` tramite `0x0013b0d8`, solo se i flag
  `0x002fa0da` e `0x002f9942` sono spenti. Non toccano lo stato di gioco. Nell'host si registrano
  come testo `NOME arg,arg,...` senza disegnare nulla.
- [Letto] `IS_MENU_OPEN` (`0x001cd5e8`) cerca il menu per nome (`0x00212e80`) e restituisce il byte `+0x0a` come
  booleano ([Ipotesi]: `0x0024aee0` = `lua_pushboolean`). Nell'host è sempre falso: in Lua 5.0 anche 0 sarebbe vero.
- [Verificato] `check_tutorial` esegue senza errori `T1_StartTurn` e `T1_StartBattle` di `Q0T1` con la griglia di
  `TUTORIAL_GAME_SET_GEMS`: al primo turno lo script suggerisce `TUTORIAL_OPPTUTE_SWAP 6,3,7,3` (coordinate da 1),
  e quello scambio forma una linea di teschi nella griglia ricostruita (`GRGSSOS*` → `GRGSSSO*`); poi apre
  `Quest_T1`. I testi sono vuoti perché `GET_TEXT` non è ricostruita. Non provato in gioco.
- Restano non ricostruite le altre funzioni `TUTORIAL_*` (`CLOSE`, `PRESS_BUTTON`, `GLOW_RECT`, `GET_HERO`,
  `GAME_OPEN/PLAY/RUN`, `OPEN_INVENTORY`, `GET_INV_MODE`, `ADD_HERO`, `ADD_MONSTER`): `Q0T2` non è ancora stato
  eseguito oltre il caricamento.

### Quest tutorial Q0T2 (2026-12-06, analisi statica e prova con i dati originali)
Codice: `GET_NUM_SPELLS` e `IS_SPELL_CASTABLE` in `decomp/ScriptHost.cpp`; prova in `tests/check_tutorial.cpp`.

- [Letto] `QUEST_BATTLE_CUSTOM(Q0T2, ..., "T2_StartTurn", "T2_StartBattle", "", "", "", "T2_Match4", "T2_Match5")`:
  `T2_Match4` e `T2_Match5` sono vuoti. Il primo turno spegne solo il danno per mossa illecita (gli altri quattro
  indicatori restano accesi) e carica la griglia con `TUTORIAL_GAME_SET_GEMS`.
- [Letto] `GET_NUM_SPELLS` (`0x001bfe20`) = numero di voci del vettore `+0x28`. `IS_SPELL_CASTABLE` (`0x001c1020`)
  copia il record dell'incantesimo dello slot, per i personaggi con il controllo applica la maggiorazione del costo
  (`0x001a0948`) e restituisce vero se i mana coprono il costo e il blocco `+0x14` è spento; [Letto] non guarda il tempo di
  attesa (lo stato dello slot lo gestisce l'interfaccia). Il risultato è un booleano ([Ipotesi] `0x0024aee0` =
  `lua_pushboolean`).
- [Verificato] Con i dati originali, per dodici turni sulla stessa griglia: tre suggerimenti sui teschi
  (`OT_MATCH_SKULLS3..5`, scambio 5,4 ↔ 6,4), poi verde (2,4 ↔ 2,5), rosso (3,7 ↔ 4,7), giallo (8,7 ↔ 8,8), blu
  (6,7 ↔ 6,8) e `Quest_T2a`; ogni scambio forma nella griglia ricostruita una linea del tipo annunciato. Non ci sono
  sequenze da 4 o 5, teschi rossi o jolly da suggerire. Con un incantesimo lanciabile gli stessi turni danno tre
  suggerimenti `OT_SPELLCASTING2..4` (`TUTORIAL_OPPTUTE_SPELL`) prima del verde. Non provato in gioco.
- L'host restituisce da `GET_TEXT` la chiave del testo (`[OT_MATCH_SKULLS3]`): comportamento solo dell'host, non
  dell'originale, la cui tabella dei testi non è ricostruita.

### Effetti permanenti `Hidden`, `WallOfFire`, `WallOfThorns` (2026-12-07, verificati in gioco)
Registrazione `analysis/board_perm.txt` (non versionata): `--inject EHID:0:1:2 --inject EWOF:0:1:2 --inject EWOT:0:1:2`
sull'eroe, 23 scambi, 21 cambi di turno.

- [Verificato] Gli effetti sono applicati con durata 0 (permanenti: `EHID:0`, `EWOF:0`, `EWOT:0`).
- [Verificato] `Hidden`: quando l'eroe subisce danno, `OnReceiveDamage` porta la durata a 1 e l'effetto scade al turno
  seguente (`EHID:1` poi assente).
- [Verificato in gioco, 2026-12-07] Il raddoppio del danno inflitto (`OnGiveDamage` di `Hidden`): registrazioni
  `board_hidden.txt` (`--inject EHID:0:1:0`) e `board_hidden3.txt` (`--keep EHID:0`, effetto riapplicato a ogni
  risoluzione in cui manca): il mostro perde vita con `Hidden` attivo (−14 in una, −8, −14, −14 e due cali di 1 nell'altra) e il
  modello coincide su 7/7 e 17/17 premi. Prova negativa: togliendo `Hidden` dal modello la vita prevista del mostro è 126
  contro 121 e 81 contro 76 reale, quindi il confronto dipende davvero dal gestore.
- [Verificato] `WallOfFire` e `WallOfThorns`: a inizio turno dell'eroe il mana di fuoco o di terra scende di 2 (non sotto 0) e,
  se arriva a 0, la durata passa a 1 e l'effetto scade al turno dopo; i colpi del mostro consumano quel mana prima
  della vita (vita dell'eroe invariata a 131 per tutta la registrazione). Premi e danni: 26 su 26 confronti, 0 diversi.
- [Verificato] Il replay confronta dopo ogni inizio di turno blocco, durate degli effetti e mana: 42 confronti, 0 diversi.
  [Letto] Gli eventi `duration`, `clear` e `add` dentro `0x00164318` sono a metà turno: il confronto si fa sul primo
  evento che non è interno (prima l'istantaneo dell'evento `duration` dava una differenza apparente).

### Cursore del tabellone (2026-12-07, trovato con una scansione differenziale della RAM)
Strumenti: `tools/pcsx2_ram_snapshot.py` (salva la RAM dell'EE), `tools/pcsx2_cursor.py` (legge il cursore, `--set` cambia la gemma).

- [Verificato] Il cursore sono due interi globali: colonna con base 0 a `0x002f919c`, riga con base 1 a `0x002f91a0`, la
  stessa convenzione delle celle (`cella(x, y)` a `griglia + x*0x48 + y*8`, righe 1-8). Posizioni provate in gioco con il
  tabellone fermo sul turno dell'eroe: (colonna 1, riga 1) → 0,1; (8,1) → 7,1; (8,8) → 7,8; (3,5) → 2,5. Quattro su quattro.
- Metodo: istantanee della RAM con il cursore in due celle sulla stessa riga; unico indirizzo che passa da 0 a 7 in una
  memoria di 32 MB; la riga si è individuata dai campi vicini e confermata con le altre posizioni.
- [Da chiarire] Se il campo vale anche fuori dallo stato 3 della griglia, e come si lega al cursore disegnato.
  I campi del tabellone `+0x364` e `+0x36c`, che sembravano candidati, cambiano anche a cursore fermo (timer o animazioni).
- `--set` scrive la gemma nella tabella delle celle (la logica la usa subito); [Ipotesi] l'immagine sullo schermo si
  aggiorna solo al ridisegno successivo. Serve a costruire situazioni di prova (linee da 4 o 5) senza dipendere
  dal caso.

### Turno extra e jolly con linee da 4 e da 5 (2026-12-07, verificati in gioco)
Registrazione `analysis/board_long.txt` (non versionata): 6 scambi dell'eroe, 8 risoluzioni. Per costruire le linee si è
cambiata a mano la gemma sotto il cursore con `tools/pcsx2_cursor.py --set` (la griglia registrata è quella modificata; il
replay prevede dallo stato registrato, quindi la modifica non lo altera).

- [Verificato] Linee da 5 (2) e da 4 (2): il gioco concede sempre il turno extra (evento `extra`, `0x00184708`); linee da 3
  (4): mai. Il replay confronta, per ogni risoluzione, il turno extra previsto da `ApplyLineRewards` con la presenza
  dell'evento nel gioco: 8 confronti, 0 diversi (nella regola: linea da 4 o più con indicatore +0x389 acceso ⇒ turno
  extra; con le linee da 3 può venire solo dal tiro di probabilità, che qui non è riuscito).
- [Verificato] Nelle due linee da 5 il jolly compare al centro della linea; griglia dopo la risoluzione uguale al
  modello in 8 casi su 8. Le linee da 5 non tirano il dado dei jolli casuali (1 tiro di probabilità per la linea da 5 di
  un solo tipo: solo quello del turno extra), le altre ne tirano 2.
- Linee: 5 di acqua, 4 di oro, 5 di stelle, 4 (seconda), più linee da 3. Premi (mana, oro, esperienza, danni) 8 su 8.
- [Verificato] (2026-12-13) Turno extra casuale su sole linee da 3: compare nelle registrazioni con i tiri (`board_ai.txt` 4, `board_effects6.txt` 3, `board_runes.txt` 2,
  `board_perm.txt` 1, `board_surcharge.txt` 1), tutti previsti dal modello. `replay_board` ora li conta («casuali con sole linee da 3»).

### Registrazioni come riferimento di regressione
Le registrazioni (`analysis/board_*.txt`, non versionate: dati ricavati dal gioco) si rileggono con
`build/replay_board.exe FILE`. Servono a controllare che una modifica non rompa la corrispondenza già
ottenuta; ciò che non contengono si registra a parte.

| File | Contenuto | Esito del replay |
|---|---|---|
| `board_rewards.txt` | premi, avversario con `ISPC` (`1:ISPC`) | 19/19 premi, 19 griglie |
| `board_effects.txt` | effetti `EFEA`/`EFAV`, senza oggetti né tiri | durate verificate; vita non riproducibile |
| `board_effects2.txt` | oggetti e livelli, senza tiri | mana, oro, xp uguali; vita non riproducibile |
| `board_effects3.txt` | tiri degli script, battaglia breve | 38/38 premi |
| `board_effects4.txt` | tiri degli script, battaglia lunga | 85/85 premi, 83/85 griglie |
| `board_effects5.txt` | veleno e malattia iniettati (`--inject`) | durate, copie, danni e bonus della quinta risoluzione verificati; griglia al passo 25 = jolly casuale |
| `board_effects6.txt` | tiri del dado di probabilità (righe `C`) | 16/16 premi, 16/16 griglie, consumo dei tiri esatto |
| `board_runes.txt` | quattro rune equipaggiate (`--rune`) | 34/34 premi, 34/34 griglie, consumo dei tiri esatto |
| `board_spells.txt` | 5 lanci (eroe e mostro), righe `K` | 5/5 costi, tempi di attesa dopo i lanci e 74/74 discese a inizio turno |
| `board_j680.txt` | `J680` inserita dopo 2 passi, linee da 5 di terra (senza e con la runa) | 2/2 premi; per sottrazione 16 previsto contro 17 reale |
| `board_surcharge.txt` | lancio di `SHWL` (non appreso) con mana scritto in memoria | 1/1 lanci; senza la riga `L` degli appresi 1 diverso (3 e 4 invece di 0) |
| `board_ai.txt` | 29 scelte del mostro (`SHID`), oggetti `ISTG` e `ICAR` | 29/29 scelte, 81/81 griglie e premi (dopo le due correzioni del replay) |
| `board_move.txt` | valutazione del tabellone e mosse del mostro (`ai.md`) | 38/38 valutazioni, 6/6 mosse, 18/18 griglie |
| `board_long.txt` | 2 linee da 5, 2 da 4 e 4 da 3 (gemme cambiate con `pcsx2_cursor.py`) | 8/8 turni extra, 8/8 griglie (jolly compresi), 8/8 premi |
| `board_hidden.txt`, `board_hidden3.txt` | `Hidden` sull'eroe (`--inject`, `--keep`), linee di teschi | 7/7 e 17/17 premi, 10/10 e 18/18 blocchi e durate; senza `Hidden` nel modello la vita del mostro differisce di 5 |
| `board_perm.txt` | `Hidden`, `WallOfFire` e `WallOfThorns` iniettati sull'eroe, 23 scambi | 26/26 premi e danni, 42/42 blocchi, durate e mana a inizio turno |
| `board_blind.txt` | `Blinded` iniettato sull'eroe (`--inject EBLI:0:1:3`), 4 scambi | 6/6 blocchi e durate dopo l'inizio del turno (durata 5 → 4, campo +0x14 a 0, blocco mantenuto al turno dopo) |
| `board_illegal.txt` | scambi (eventi `swap`/`after_swap`), tre mosse illecite | 3/3 penalità, 6 scambi leciti senza variazioni |

**Turno extra già in attesa** (risolto il 2026-12-07). [Letto] `0x001acd38`: il tiro del turno extra riuscito lo concede
solo se il turno non ne ha già uno (`turno+0x2e` = 0); le linee da 4 o più chiamano invece `0x00184708` in ogni caso.
Il modello lo prevedeva (`extra_turn_pending`), il replay non passava il valore: ora usa `+0x2e` registrato a ogni passo.
[Verificato] La differenza di `board_runes.txt` (passo 15) è sparita e i turni extra coincidono in tutte le registrazioni.
[Da chiarire] `board_steps.txt` (registrazione iniziale) fa terminare `replay_board` con un errore di memoria: formato
precedente, non più letto.

## Suggerimento di mossa e funzioni «non lette» della battaglia (2026-12-13)

- [Letto] `0x0015cd40` (4820 byte, unico chiamante `0x001aa6f8` a `0x001ab49c`) cerca il **suggerimento di mossa**: stessi scambi e stesse tabelle
  (`0x002dd7a8`, `b8`, `e8`, `0x002dd818`) di `0x0015e018`, punteggio di `0x0015e920` con `+0x44` portato a 2 (senza disturbo), raccoglie tutti gli scambi utili
  (voci da `0x148` byte), sceglie il primo massimo e restituisce la griglia dopo la mossa e la cella da indicare (quella dello scambio da cui parte la prima linea); 0 se non
  ci sono mosse. Il chiamante passa la cella a `0x0010f7c8` con «ora + 10000», che in questo eseguibile è **vuota** (`jr ra; nop`): il calcolo si fa ma il suggerimento non viene mostrato
  da qui. Senza mosse chiama `0x0010f6e8` (spegne la finestra di aiuto della griglia attiva).
- [Verificato] In una battaglia rapida `0x0015cd40` e `0x0010f7c8` si fermano dopo una mossa; a `0x0010f7c8`: `a0` = 7, `a1` = 2, `a2` = orologio (`0x00318e48`) + 10000 esatti.
  Oltre 10 secondi dopo, senza premere nulla, a schermo non compare alcuna indicazione.
- [Verificato] Funzioni Lua non presenti in `decomp/` (le famiglie `*_MANA_*` si registrano per elemento): nessuno dei 537 script di `analysis/lua_src/` le usa, a parte quelle dei tutorial
  (`Tutorials.lua`: `GET_PLATFORM`, `IS_GAMEPAD_MODE`, `QUEST_GET_CURRENT_LOCATION`, `QUEST_IS_ACTIVE`, `SET_GAMEPAD_OBJECT`, `TUTORIAL_CLOSE`).
- [Letto] Le altre funzioni che il conteggio del 2026-12-12 dava per non lette non contengono regole nuove: `0x001a7518` / `0x001a7858` costruttori di
  `cGemMovementSwap` (velocità 250) e `cGemMovementIllegal` (0,5 / 0,25); `0x001a7d10` aggiunge un movimento alla lista; `0x001b1cd8` crea un effetto grafico vivo;
  `0x001b0fa8` disegna un effetto; `0x001b5478` / `0x001ddc28` / `0x001dd810` eventi degli oggetti grafici verso Lua; `0x00165000` conta i bersagli per relazione
  (0 sé, 1 «c'è un nemico», 2 nemici, 3 alleati, 4 nemici anche morti; usata da `0x001acd38`, `GET_NUM_ENEMIES`); `0x001a71c8` / `0x001a52a0` valori delle abilità per i testi di aiuto;
  `0x001aa3c8` avvisa del lancio di un incantesimo del mostro (saette, attesa di 1000); `0x00113258` e le altre in `0x0010f???` accendono cursori e finestre a inizio turno;
  `0x001b8638`..`0x001ba158` sono gli eventi delle missioni smistati da `0x001a0368` (`quests.md`); le restanti vicine alle radici sono costruttori di gestori e piccoli accessori.

