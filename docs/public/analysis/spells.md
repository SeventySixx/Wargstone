# Incantesimi e blocco degli incantesimi

Stato: ricostruzione di condizioni di lancio, costo, resistenza, tempi di attesa e ganci, con prova su una
registrazione in gioco (2026-12-06, `analysis/board_spells.txt`, non versionata). Codice: `decomp/Spells.{hpp,cpp}`
(`SpellTable`, `CanCastSlot`, `CastSlot`, `ChooseMonsterSpell`, `ResistedElement`), campi di `Combatant`, `StartTurn`
in `decomp/StatusEffects.cpp`. Prove: `tests/test_board.cpp`, `build/check_spells.exe`, controllo nel replay.

## Dati
- [Verificato] Record dell'incantesimo (0x30 byte, tabella a `*(*0x002f5d08)`, letta in PCSX2 contro gli XML): `+0` codice,
  `+0x10` quattro `short` di costo nell'ordine terra, fuoco, aria, acqua (come `Combatant::mana`), `+0x18` tipo di
  bersaglio (`none` 0, `row` 2, `grid` 3), `+0x1c` `score`, `+0x20`/`+0x24` `masks`/`keys`, `+0x28` `cooldown`
  (elemento `Data`, assente = 0). XML `Assets/Spells/XXXX.xml`: `Spell id`, `Cost` (earth, fire, air, water), `Learn`,
  `Data cooldown`, `Input type`, `Script`. Lettore: `SpellTable::LoadXml` (stringhe UTF-16LE dopo 8 + il primo u32).
- [Verificato] Record del giocatore (0xa8 byte): `+0x14` blocco degli incantesimi, `+0x28` elenco dei codici (indici
  nella tabella), `+0x38` tempi di attesa base (= `cooldown` dell'XML), `+0x48` tempi di attesa correnti, `+0x84`
  quattro resistenze agli incantesimi (nella registrazione sempre 0; origine [Da chiarire]; non coincidono con
  `+0x94`, le resistenze temporanee). Il tracciatore le scrive nelle righe `K`.

## Blocco (`+0x14`)
- [Letto] `DISALLOW_SPELLS_THIS_TURN` (`0x001be7c0`, `FUN_001654d0`) azzera il campo del giocatore di turno;
  `0x00164318` (inizio turno) lo riaccende, `CLEAR_STATUS_EFFECTS` pure. Lo spegne l'effetto `Blinded`
  (`OnStartTurn`). Lettori del campo: `IS_SPELL_CASTABLE` (`0x001c1020`), il lancio del giocatore (`0x001135d8`) e la
  scelta del mostro (`0x0015ebb8`), tutti in aggiunta ai mana. Nella registrazione il campo è sempre 1
  ([Verificato] il caso senza blocco).
- [Verificato in gioco, 2026-12-06] `Blinded` (`EBLI`, durata 5, applicato con `--inject` all'eroe): al suo turno
  successivo il campo `+0x14` passa a 0 e la durata scende a 4; i pulsanti degli incantesimi sono disabilitati e
  sul ritratto compare il simbolo di accecato. Il blocco resta anche al turno seguente dell'eroe (la durata è di
  5 turni suoi, non di uno). Registrazione `board_blind.txt`: 6 confronti di blocco e durate dopo l'inizio del
  turno, 0 diversi dal modello (`StartTurn`: durata, riaccensione del campo, poi `OnStartTurn` degli effetti).

## Lancio
- [Letto] Giocatore (`0x001135d8`): serve tempo di attesa corrente ≤ 0 (o slot oltre il vettore), stato 3 della griglia,
  turno proprio, flag `+0x10`, `+0x11` e `+0x12` (vivo), blocco spento e mana ≥ costo. Costo senza bersaglio
  (`+0x18` = 0): `FUN_001d4190` mette in coda l'evento `0x6b`; con bersaglio apre la scelta (`0x00113a28`).
  `IS_SPELL_CASTABLE` non controlla il tempo di attesa.
- [Letto] Mostro (`0x0015ebb8` scelta, `0x0015ee90` esecuzione): per ogni slot in ordine, blocco spento, mana ≥ costo,
  tempo di attesa non positivo; poi, con difficoltà (`+0x44` dell'oggetto di gioco) 0 un tiro 1..100 < 50 scarta,
  con 1 < 25 scarta, altrimenti nessun tiro; infine `ShouldAICastSpell` dello script (`0x001b5b50`).
- [Letto] Esecuzione (`0x0015ee90`): 1) tiro di resistenza dell'avversario (`0x001658f8`): per ogni elemento con costo > 0
  e resistenza `+0x84` > 0, un tiro 1..100 ≤ resistenza lo fa resistere, restituendo l'indice + 1; 2) senza
  resistenza `0x001a07e8` imposta `*(0x00182368 + 0x14)` al record e chiama `CastSpell(indice)` (`0x001b58c8`), che con
  `HANDLE_SPELL_COST` (`0x001c0aa8`) sottrae il costo e alza il flag `+0x10` del gestore; con resistenza si mostra
  l'effetto dell'elemento e lo script non gira; 3) se il flag non è alzato il costo si sottrae comunque; 4) se il tempo
  base dello slot è > 0 il corrente diventa base + 1; 5) `0x001a0850`: `OnCastSpell` di chi lancia, poi
  `OnEnemyCastSpell` per ogni avversario; 6) stato 2 della griglia (`0x001a92a0`: la risoluzione e il passaggio del
  turno seguono come per uno scambio, vedi `board.md`).
- [Letto] Maggiorazione (`0x001a0948`, solo nei controlli del giocatore: `IS_SPELL_CASTABLE`, `0x001135d8`): per i
  personaggi con il flag `+0x10` il costo cresce della metà (troncata) se l'incantesimo non compare nell'elenco
  `+0xd0` del personaggio (voci da 12 byte: codice, +4, +8) o la voce ha `+8` ≠ 0. [Verificato in gioco,
  2026-12-07] L'elenco è quello degli incantesimi appresi (14 voci dell'eroe, tutte con `+8` = 0: `STHR SDIV SCHL SSTU STRM
  SFAV SCOU SPRO SCHG SVIG SKLO SSOS SCHV SPAU`); `SHWL`, tra gli slot dell'eroe ma assente dall'elenco, costa di più.
  [Verificato] Il costo maggiorato vale anche per il pagamento: il lancio del giocatore (`0x00113a28`) applica
  `0x001a0948` a una copia del record, esegue il lancio con quella copia e sottrae i costi della copia. L'ipotesi
  precedente "si paga il costo del record" era sbagliata. Codice: `SpellCost` in `decomp/Spells.cpp`.
- [Letto] Tempi di attesa: a inizio turno (`0x00164318`) scendono di uno i tempi positivi dell'AVVERSARIO di chi inizia.

## Verifica in gioco
Registrazione `board_spells.txt` (tracciatore con eventi `cast`/`ai_cast` e righe `K`): 5 lanci (eroe `SDIV`, `SFAV`,
`SSTU` due volte, mostro `STHU`), 101 passi, 38 scambi.
- [Verificato] Costo: 5 lanci su 5 con mana dopo = mana prima − costo (compreso il lancio del mostro, 15 di fuoco).
- [Verificato] Tempo di attesa: `SSTU` (base 2) passa a 3 dopo il lancio ed è di nuovo 0 dopo tre inizi di turno del
  mostro; 74 controlli su 74 delle variazioni a ogni `turn` (scende solo il tempo di chi non inizia).
- [Verificato dall'utente in gioco] Durante i turni di ricarica il bottone di `SSTU` è disabilitato e non si può
  rilanciare: coerente con la condizione "tempo di attesa corrente ≤ 0" di `0x001135d8` (il 74/74 delle discese dice
  quanti turni dura).
### Prova della maggiorazione con `SHWL` (2026-12-07)
Registrazione `analysis/board_surcharge.txt` (non versionata). `SHWL` costa 6 di fuoco e 8 di aria; maggiorato (+50%,
troncato) 9 e 12. Mana dell'eroe scritto in memoria (`write_memory` su `+0x60`), pulsanti osservati dall'utente:
- terra 6, fuoco 6, aria 8: `SSTU` (6 terra, 5 fuoco, appreso) **attivo**, `SHWL` **spento**;
- fuoco 9, aria 12: `SHWL` **attivo**; fuoco 8, aria 12: **spento**; fuoco 9, aria 11: **spento** (soglie esatte);
- lancio con terra 6, fuoco 9, aria 12: dopo il lancio fuoco 0 e aria 0 (con il costo del record sarebbero 3 e 4).
  Lo script (`+4` di terra, durata di `Fear` = 5 + aria/5 = 7 con aria 12) gira prima del pagamento: terra 6 → 10, `EFEA 7`.
- Il replay (con la riga `L` degli incantesimi appresi) coincide (1 lancio, 0 diversi); senza di essa prevede 3 e 4 di
  fuoco e aria (1 diverso). Il tracciatore scrive ora la riga `L giocatore CODICE...`; il replay, senza la riga, considera
  appresi tutti gli slot (nessuna maggiorazione). [Letto] Gli script degli incantesimi non girano nel replay: il solo
  effetto sul mana registrato finora, quello di `SHWL`, è riprodotto a mano (`Assets/Spells/SHWL.lua`).
- Non verificato: il caso `+8` ≠ 0 delle voci dell'elenco; la maggiorazione nei controlli del mostro (non applicata).

### Prova della resistenza (2026-12-07)
Registrazione `analysis/board_resist.txt` (non versionata).
- [Letto] `0x001634e0` (chiamata dal ciclo di aggiornamento, `0x001110a0`) ricalcola le resistenze ogni 1000 tick:
  per ogni personaggio e ogni elemento `i` (0 terra, 1 fuoco, 2 aria, 3 acqua) il record `+0x84 + 4*i` diventa il valore
  della funzione virtuale `+0x4c` dell'oggetto (codice `0x12`, base `personaggio+0x98+4*i`, livello `personaggio+0x30`),
  limitato a 0..100. La base viene dal file del mostro e al valore si aggiunge `morale / 20` (`gamedata.md`).
  [Verificato] Scrivere solo il record `+0x84` non basta: dopo pochi secondi torna a 0 (watchpoint
  in scrittura: scrive `0x00163610`, `sw v0,132(s0)`). Scrivendo 100 in `personaggio+0x98` (terra) del mostro la
  resistenza del record diventa 100 e resta stabile.
- [Verificato in gioco] Mostro con resistenza alla terra 100, eroe con mana 12/12/0/0, lancio di `STRM` (7 terra, 7 fuoco,
  appreso): mana 5/5 (pagato il costo del record), messaggio "incantesimo contrastato" (osservato dall'utente), nessun
  danno (vita del mostro invariata a 68), nessun evento `cast` (`0x001a07e8` non raggiunto: lo script non gira). Coincide
  con il modello (`CastSlot` con `ResistedElement`, test in `test_board.cpp`). Controllo senza resistenza: `SSTU` lanciato
  prima con resistenza 0 ha stordito il mostro e fatto danno.
- Non verificato: i casi con resistenza tra 1 e 99 (tiro 1..100 ≤ resistenza, non deterministico), la resistenza
  dell'eroe contro i lanci del mostro, il valore del tempo di attesa dopo un lancio resistito (`STRM` ha base 0).

### Prova della scelta del mostro (2026-12-07)
Registrazione `analysis/board_ai.txt` (non versionata): mostro con il solo `SHID` (5 terra, 3 aria, 5 acqua), mana
portato a 20 a ogni cambio di turno (`--feed 1:20`), difficoltà (`+0x44`) 1. Il tracciatore scrive le righe `A`
(`choose`, `roll0`/`roll1`, `eval`, `should`).
- [Verificato in gioco] 29 scelte: con il tiro 1..100 < 25 lo slot è scartato senza interpellare lo script (8 volte);
  altrimenti `ShouldAICastSpell` gira (21 volte). `SHID` risponde 1 solo con `PERCENTILE_CHANCE_SYNC` >= 50,
  `EVALUATE_BOARD` <= 30 e senza `Hidden`: un solo lancio (voto 27, tiro 52). Il replay rifà ogni scelta con
  `ChooseMonsterSpell` e lo script originale: 29/29 coincidono (risposta, lancio, tiri consumati).
- `EVALUATE_BOARD` (`0x001be7e8` -> `0x0015e018`) è ricostruita e verificata in `ai.md`; il confronto della scelta usa
  il valore registrato.
- Non verificato: difficoltà 0 e altri valori, più slot (ordine e primo che risponde 1), il caso in cui solo `Hidden`
  fa rispondere 0.

- [Non provato] Resistenze tra 1 e 99, incantesimi con bersaglio.
