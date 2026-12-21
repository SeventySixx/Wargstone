# Mappa e viaggio

Codice: `decomp/WorldMap`; prove in `tests/test_hero_save.cpp`; strumento `tests/play_map.cpp`
(`build/play_map.exe [DESTINAZIONE [PARTENZA]]`).

## Dati
- 20 città (`Assets/Cities/C*.xml`: `x`, `y`, `level`, `visible`, `income`), 40 punti di passaggio
  (`Cities/Waypoints.xml`), 28 rovine (`Assets/Ruins`), 93 strade (`Cities/Roads.xml`), 57 incontri.
- [Letto] Un luogo si vede secondo la voce del salvataggio (byte 7), altrimenti secondo il file; una strada si vede se
  si vedono entrambi i capi (`0x001703b8`).

## Percorso e giorni — [Letto]
- Percorso (`0x00174048`): A* fra i luoghi visibili; costo e stima sono la distanza in linea retta, troncata.
- Destinazione (`0x00135690`): una città richiede che l'eroe abbia il suo `level`.
- Giorni di una strada (`0x001dac38`): `max(1, lunghezza / 40)`. Con una cavalcatura diventano
  `max(1, giorni + 1 - velocità)` (`0x0016b7e0`): una cavalcatura di velocità 0 rallenta di un giorno.

## Una tratta (`0x0016b7e0`) — [Letto]
1. A metà strada, se c'è un incontro, si ferma ed esegue `OnExecute` (battaglia di tipo 2). `OnComplete` chiama
   `QUEST_ENCOUNTER_CONTINUE` (`0x001c5a80`) o `QUEST_ENCOUNTER_TURNBACK` (`0x001c64f8`): tornando indietro il viaggio
   finisce al luogo di partenza della tratta, senza spendere giorni.
2. All'arrivo: avanza la data, si ritira la rendita della città (`0x0016bc20`, passa per `OnReceiveGold`), le missioni
   attive ricevono `OnEnterLocation`.
3. Se il viaggio continua, al più un incontro compare o sparisce (`0x00163188`): si parte da un indice a caso e si
   saltano quelli che toccano i capi della tratta appena fatta; compare solo su una strada visibile e libera.

## Date, rendite, ribellioni (`0x0018de18`) — [Letto]
Il mese è `(giorno % 360) / 30`. Quando cambia, ogni città conquistata e non ribelle accumula la sua rendita (+50% con
l'edificio 7), senza sommarla a quella non ritirata; poi ognuna può ribellarsi con probabilità 0,5% (0,25% con
l'edificio 6). La prima che si ribella ferma il viaggio.

## Assedio — [Letto]
- Menu del luogo (`0x00172e28`): «Assedio!» se la città non è conquistata e l'eroe ha l'edificio 4, oppure se è in
  rivolta (senza edificio); mai con stato 3 (chiusa) o 4 (chiusa con missioni). Gli stati (`StandardConstants.lua`):
  0 disponibile, 1 iniziale (non rende), 2 solo assedio, 3, 4. Una città in rivolta non offre missioni.
- Difensori (`0x00166268`, battaglia di tipo 6): il mostro `MCIT` senza cambio di livello, con i 4 oggetti e gli
  incantesimi dell'XML della città. Il nome mostrato è quello della città ([Verificato] in gioco).
- Esito (`0x00165bc8`, `0x0018c1c0`): conquistata = vittoria; la vittoria toglie la rivolta; stato 0, visibile, rendita
  da ritirare azzerata. La seconda città conquistata mostra l'avviso sulle ribellioni (`[SIEGE_SUCCESS_BIG]`).
- Prova: `build/play_battle.exe --save SALVATAGGIO --siege CITTÀ`; i 20 assedi automatici finiscono senza errori.

## Menu del luogo — [Letto] `0x00172e28`
In ordine: «La tua Cittadella» o «Assedio!»; «Ottieni missioni» (stato diverso da 2 e 3); «Taverna» (stato diverso da
2, 3, 4 e almeno una voce da raccontare); «Bottega» (stato diverso da 2, 3, 4); «Inventario eroe» (sempre, anche fuori
dalle città); un'azione per ogni missione in corso che ne ha una qui; «Cerca le Rune» (Forgia, runa non posseduta).
Una città in rivolta offre solo assedio, inventario ed eventualmente le rune.

## Voci della Taverna
- 55 file `Assets/Rumors/U*.xml`: città, costo, `sticky`, condizione (nessuna, voce già sentita, missione conclusa,
  livello, oro, oggetto).
- [Letto] `0x0017d9f8`: voce offerta se è del luogo (o senza luogo), non ancora sentita e con la condizione vera; in
  città solo se non è in rivolta e l'eroe ne ha il livello (`0x001d9550`).
- [Letto] `0x001586e8`, `0x0018cd70`: si paga il costo; la voce va in testa all'elenco dell'eroe (+0x150, 8 byte:
  codice, fissa), dopo le fisse (al più tre) se non è fissa.
- [Verificato] In gioco (2026-12-08), Gruuldok: Taverna presente; comprata `U014` (25 oro), finita subito dopo le tre
  fisse. (Posizione raggiunta scrivendo in memoria quella dell'eroe e l'icona sulla mappa.)
- Prova: `build/play_map.exe --at CITTÀ`.

## Non ricostruito
- Il movimento a schermo (la grafica è in `tools/map_draw.py`, vedi `ui.md`); l'inversione di marcia chiesta dal giocatore (`0x0016c068`).
- [Da chiarire] L'ordine degli incontri nel gestore (usiamo quello dei codici) e il generatore usato per le
  probabilità: i risultati casuali non coincidono con il gioco.

## Verifica
- [Verificato] In gioco (2026-12-08), cavaliere con il lupo (velocità 2), da Bartonia a Dhun-Kor, letto in memoria:
  giorno da 1008 a 1013 (tratte da 1, 1 e 3 giorni), oro da 11493 a 11568 (rendita di 75 ritirata e azzerata), come
  calcolato prima del viaggio. Il percorso a schermo non è stato registrato tratta per tratta.
- [Verificato] In gioco (2026-12-08), da Dhun-Kor a Il Trarg: Lupo incontrato fra Elenia e Il Trarg, giorno 1023
  all'arrivo; al cambio di mese (giorno 1020) le sette città che rendono hanno esattamente la rendita calcolata (+50%),
  quella iniziale (stato 1) niente.
- [Verificato] Assedio di Il Trarg: `MCIT` livello 15, vita 215, i 4 oggetti e `SCHG` come previsto; dopo la vittoria
  la città è conquistata, stato 0, senza rendita da ritirare.
- [Pianificato] In gioco: un incontro perso con il ritorno indietro, una ribellione e la riconquista.
