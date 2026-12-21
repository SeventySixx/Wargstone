# Modulo pilota: oro dell'eroe

Rilevazioni del 2026-12-05 su `SLES_549.95`. Esito della verifica dinamica in fondo.

## Funzioni
| Indirizzo | Nome | Ruolo | Stato |
|---|---|---|---|
| `0x001bc820` | `luaapi_ADD_GOLD` | (indice, quantità): modifica, somma, limite 99999 | [Letta] |
| `0x001c2560` | `luaapi_SUBTRACT_GOLD` | (indice, quantità): sottrae, limite 0 | [Letta] |
| `0x0014bb80` | acquisto in negozio (chiamata da `cShopMenu::vf11` e `0x0014a038`) | sottrae il prezzo, limite solo superiore | [Letta], un caso [Verificata] |
| `0x0014be30` | vendita in negozio (chiamata da `cShopMenu::vf11` e `0x0014a010`) | somma il prezzo, limite solo superiore | [Letta]; somma [Verificata] |
| `0x001acd38` | risoluzione delle gemme sul tabellone (chiamata da `0x001ac2d8`) | tipo 5: oro, come `ADD_GOLD` | [Letta]; oro [Verificata] |
| `0x00159ca0` | `cVictoryMenu::vf19`, fine battaglia | due somme di oro, come `ADD_GOLD` | [Letta]; oro [Verificata] |
| `0x0016bc20` | riscossione delle tasse di una città (chiamata da `0x0016b7e0`) | modificatore, somma, limite 99999 | [Letta]; scrittura e limite [Verificata] |
| `0x001bf500` | `luaapi_GET_GOLD` | restituisce `+0x80` | decompilato |
| `0x0013fec8` | ricompensa di missione (da `QUEST_REWARD_GOLD`) | registra la ricompensa, poi stessa somma di `ADD_GOLD` | [Letta]; somma [Verificata] |
| `0x001cd458` | `luaapi_QUEST_SPEND_GOLD` | sottrae, limite 0 | decompilato |
| `0x001c9a20` | `luaapi_QUEST_GET_GOLD` | restituisce `+0x80` | decompilato |
| `0x00186348` / `0x00193a98` | `cCharacter::vf09` / `cHero::vf09` | modificatore di valori (tipo, quantità, indice) | decompilato |
| `0x001b76c8` | richiamo di `OnReceiveGold` (stringa a `0x002e3c20`) | tipo `0x10` | decompilato |

## Dati
- `cHero + 0x80`: oro (intero a 32 bit). [Letta] l'uso; il significato deriva dai nomi Lua.
- `cHero + 0x30`: indice del personaggio passato agli script. [Ipotesi]
- `cHero + 0x34`: indirizzo registrato in `cDataProtectionManager`. [Ipotesi] inizio dell'area protetta.
- `cHero + 0xa8`: byte posto a 1 dopo la modifica. [Ipotesi] "modificato".
- `cHero + 0xac`: puntatore alla vtable (`0x002c9e78` per `cHero`).
- Argomento «indice» delle funzioni Lua: elemento di un array di record da `0xa8` byte il cui primo campo
  è il puntatore al personaggio (`0x00165220`, singleton a `0x002f5a68`). Non viene controllato.

## `cDataProtectionManager`
Nome originale (vtable). Ogni scrittura dell'oro è racchiusa tra `0x001626e0` e `0x00162770`.
Le funzioni che farebbero il controllo sono vuote in questo eseguibile: `0x001624c0` restituisce 1,
`0x001629d0` ritorna subito. Non sono state ricostruite.

## Modificatori (solo ricompense positive di tipo `0x10`)
- `cCharacter::vf09` agisce solo se il campo `+0x1c` del singleton di `0x00165ab8` vale 1, 3 o 4
  ([Da chiarire] significato).
- Ordine: effetti nell'elenco del record di combattimento (`cStatusEffectManager`), poi fino a 4 elementi
  indicati a `+0x88` (`cItemManager`). Per il tipo `0x10`, `cHero::vf09` non aggiunge altro.
- Ogni gestore riceve `(valore, indice)` e restituisce il nuovo valore, troncato a intero.
  Se lo script non definisce la funzione il valore resta; se restituisce un non numero diventa 0.
- Protezioni contro la ricorsione e flag di attivazione degli script (`0x002f750c`) non sono ricostruiti.

## Codice
`decomp/cHero.hpp`, `decomp/cHero.cpp`; test `tests/test_hero_gold.cpp`.
La selezione dei gestori attivi non è ricostruita: il chiamante li fornisce.

## Da chiarire
- [Letto] (2026-12-13) `cTavernMenu::vf11` (`0x001586e8`) è l'acquisto di una voce alla Taverna: se il prezzo (voce `+0x20`) non supera l'oro, lo sottrae (limite superiore 99999),
  segna la voce come ascoltata (`0x0017d920`) e apre il testo. Regola già in `decomp/CityMenu.cpp`.
- Altre scritture dell'oro: il limite 99999 compare anche in `cTavernMenu::vf11` e in altre funzioni
  non ancora lette.
- In memoria esisteva un secondo oggetto con vtable `cHero` (oro a `0x00E87BD0`, 208, mai scritto):
  ruolo ignoto.
- `0x0018e538`, chiamata dopo la ricompensa di missione.

## Verifica in PCSX2 — eseguita dall'utente
PCSX2 2.8.2, debugger R5900.

| Dato | Valore osservato |
|---|---|
| Oggetto `cHero` | `0x00E92960` |
| Oro (`+0x80`) | `0x00E929E0`, da 8710 a 8655 |
| Vptr (`+0xAC`, `0x00E92A0C`) | `0x002C9E78` (byte `78 9E 2C 00`) |
| Istruzione di scrittura | `0x0014BC18` `sw v1,0x80(s2)`, nel delay slot della `jal` a `0x0014BC14` (dove si è fermato il PC) |
| `s2`, `s1` | `0x00E92960`, `0x00E92994` (= base `+0x34`) |
| `v1`, `s0` | `0x21CF` (8655) |

Il contatore HITS mostrava 0 ([Da chiarire]). Gli indirizzi dell'oggetto valgono per quella sessione.

Cosa risulta [Verificata]: offset dell'oro e del vptr, vtable di `cHero`, scrittura dell'oro in `0x0014BC18`,
`+0x34` usato nella stessa funzione per la protezione dati.

Cosa **non** era stata verificata in quella sessione (vedi le successive sotto): `ADD_GOLD`, `SUBTRACT_GOLD`, ricompense di missione, vendita,
limite 99999, assenza del limite inferiore, modificatori `OnReceiveGold`.

## Nell'acquisto (`0x0014bb80`)
- Prezzo: campo `+0x18` di un record da `0x1c` byte; indice in `this+0xe0`, array in `this+0x48`. [Letta]
- Primo campo del record: 1 o 2 selezionano azioni diverse dopo il pagamento. [Ipotesi] tipo di merce.
- La funzione non controlla che l'oro basti; [Da chiarire] se lo faccia il chiamante.

## Verifica con PCSX2-MCP — partita dell'utente, registrata da `tools/pcsx2_watch_gold.py`
PCSX2 2.8.2 con DebugServer. Oro a `0x00E929E0`. Registro locale: `analysis/gold_watch.jsonl`.

| Store | Funzione | Oro prima → dopo | Chiamante |
|---|---|---|---|
| `0x0014beb4` `sw v1,0x80(s3)` | vendita `0x0014be30` | 9392 → 9592 | `0x0014a010` |
| `0x001ad0a8` `sw v0,0x80(s1)` | `0x001acd38` | 8 scritture, da 9592 a 9615 (+1…+5) | `0x001ac2d8` |
| `0x0015a530` `sw v0,0x80(s1)` | `cVictoryMenu::vf19` | 9615 → 9624 | |
| `0x0015a8a8` `sw v0,0x80(s1)` | `cVictoryMenu::vf19` | 9624 → 9628 | |

La funzione di ogni store è dedotta dal backtrace e dal binario; il tipo di azione in gioco (monete,
fine battaglia) dal codice letto, non da un'osservazione annotata durante la partita.
L'utente conferma che il negozio mostrava 200 come prezzo di vendita: nuovo oro = vecchio + prezzo
[Verificata]. L'utente ha giocato un livello senza completare missioni che diano oro.

### Ricompensa di missione — seconda partita (`analysis/gold_watch_quest.jsonl`)
| Store | Funzione | Oro prima → dopo | Chiamante |
|---|---|---|---|
| `0x00140380` `sw v0,0x80(s1)` | `0x0013fec8` | 9835 → 9935 (+100) | `0x001cc010` `luaapi_QUEST_REWARD_GOLD` |

[Verificata] la scrittura e il percorso Lua → `0x0013fec8` → oro. [Letta] prima della somma il
modificatore `vf09` di tipo `0x10` e dopo il limite 99999. L'utente conferma che il gioco mostrava
100 come ricompensa: nuovo oro = vecchio + ricompensa [Verificata], in questo caso senza variazioni
dovute ai modificatori.

Nella stessa partita, a fine battaglia: 9652 → 9775 (+123) e 9775 → 9835 (+60).

Non verificati in quella partita: `ADD_GOLD`, `SUBTRACT_GOLD`, il limite 99999 e i modificatori attivi.

### Limite 99999 — terza prova (`analysis/gold_watch_cap.jsonl`)
Oro portato a 99998 scrivendo in memoria, poi riscossione di tasse per 75 (valore riferito dall'utente).

| Store | Istruzione | Oro prima → dopo |
|---|---|---|
| `0x0016be7c` | `sw v0,0x80(s1)` | 99998 → 100073 |
| `0x0016be80` | `sw a0,0x80(s1)` | 100073 → 99999 |

[Verificata] il limite superiore in `0x0016bc20`: prima viene scritta la somma completa, poi 99999.
[Letta] la stessa coppia di istruzioni negli altri percorsi di somma, dove il limite non è stato provato.
La memory card di prova non è stata modificata.

Restano non verificati: `ADD_GOLD`, `SUBTRACT_GOLD` e i modificatori attivi (questi provati dopo, sotto).

### Modificatore attivo — quarta prova (`tools/pcsx2_trace_gold_modifier.py`)
Anello di rubini (`IRBR`, `OnReceiveGold` restituisce `value * 3`) inserito scrivendo il suo indice (124)
nel quarto slot (`cHero+0x94`) a battaglia iniziata; poi ripristinato. Valori letti prima e dopo `vf09`.

| Punto | Eroe con anello | Avversario senza oggetti |
|---|---|---|
| Tabellone `0x001ad074` | 3 → 9, 1 → 3, 4 → 12 | invariato |
| Fine battaglia `0x0015a504` | 32 → 96 | |
| Bonus `0x0015a87c` | 15 → 45 | |

[Verificata] l'effetto del gestore, solo per chi ha l'oggetto: la somma dei valori modificati coincide
con l'oro finale (10149 → 10371). L'anello vale anche per le somme di fine battaglia, non solo per le
monete abbinate come dice la descrizione in gioco. In una battaglia precedente senza modificatori
(registro `gold_modifier.jsonl`) il valore è uscito invariato da `vf09`.

Un primo tentativo, con l'anello inserito fuori battaglia, non ha avuto effetto: dopo la battaglia
lo slot conteneva di nuovo l'oggetto originale ([Da chiarire] quando venga riscritto).

## Oggetti equipaggiati
- `cHero+0x88`: quattro indici a 32 bit, `-1` = vuoto. [Verificato]
- Tabella oggetti: `*(*0x002f5af8)`, record da `0x28` byte; i primi 4 byte sono il codice dell'oggetto,
  `+0x12` il prezzo (16 bit; 250 per `IRBR`, come nel file dati). [Verificato] per `IRBR`.

## Letto in `0x001acd38` e `cVictoryMenu::vf19` — [Ipotesi] sul significato
- Tipo di gemma 5: oro (`+0x80`), modificatore di tipo `0x10`.
- Tipo di gemma 6: `+0x58`, modificatore `0x0f`, limite 99999 (forse esperienza).
- Altri tipi, tranne 4: quattro valori da `+0x60` con massimi da `+0x70`, modificatore `0x0d` (forse mana).
- A fine battaglia la seconda somma d'oro è il valore a `+0x54` del record di battaglia: la prima
  quantità moltiplicata per una percentuale (`0x001869a8`, argomento 8) divisa per 100.
