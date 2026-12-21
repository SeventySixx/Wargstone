# Rune

Stato: analisi statica, prova con i dati originali e **verifica in gioco** (2026-12-06, tre rune su quattro;
vedi "Verifica in gioco"). Codice: `decomp/RuneTable.{hpp,cpp}`, `decomp/ScriptHost.cpp`, prove in `tests/test_board.cpp`
e `tests/check_runes.cpp`.

## Codice di una runa
- [Letto] Una runa è un oggetto con codice di 4 caratteri: `'J'`, base, modificatore, potere. La parola a 32 bit è
  `c0 | c1<<8 | c2<<16 | c3<<24` (`QUEST_ADD_RUNE` `0x001c6d60`, `QUEST_HERO_HAS_RUNE` `0x001ca778`).
- [Letto] Il dispatcher degli oggetti (`0x00199948`) mette la parola in cima a una pila nel gestore oggetti
  (`0x0016edc0`, `+0x3c..+0x40`) e, se il primo carattere è `J`, usa la tabella Lua `JXXX` (stringa a `0x002e0100`)
  invece del codice. La pila si svuota di un elemento al ritorno. Tipi chiamati: 1 `OnStartBattle`, 2 `OnVictory`,
  3 `OnDefeat`, 4 `OnStartTurn`, 5 `OnQuerySkill`, 6 `OnCastSpell`, 7 `OnEnemyCastSpell`, 8 `OnExtraTurn`,
  9 `OnMatch4`, 10 `OnMatch5`, 0x0b `OnReceiveDamage`, 0x0c `OnGiveDamage`, 0x0d `OnReceiveMana`,
  0x0f `OnReceiveXP`, 0x10 `OnReceiveGold`, 0x12 `OnQueryResistance` (nomi dalle stringhe usate da ogni funzione).
  `OnUseMana` non ha un tipo nel dispatcher ([Verificato] manca nel `switch`).
- [Letto] `GET_CURRENT_RUNE_CODE(RUNE_BASE|RUNE_MODIFIER|RUNE_POWER)` (`0x001becc0`, costanti 0, 1, 2) restituisce il
  carattere del byte 1, 2 o 3 della parola in cima alla pila.

## Dati
- [Letto] `GET_CURRENT_RUNE_BASEDATA` (`0x001beba8`): `int((dato_base + data_add) * data_mult + 0.5)`, con base dal
  byte 1 e modificatore dal byte 2. `GET_CURRENT_RUNE_POWERDATA` (`0x001bedd0`): `int((dato_potere + power_add) *
  power_mult + 0.5)`, con potere dal byte 3 e modificatore dal byte 2. Un carattere sconosciuto dà il primo
  record della tabella (`0x0017f5e0`).
- [Verificato] I valori attesi dalle descrizioni inglesi (`English/RunesText.xml`) coincidono con la formula per tutti
  i modificatori: Caos −1 alla base e +150% al potere (×2,5), Giganti +3 e −50% (×0,5), Dei +3 e +100%, ecc.
- [Ipotesi] Il layout dei record in memoria (base `+0x24` dato; modificatore `+0x24..+0x30` quattro float; potere
  `+0x28` dato) non è stato letto dal caricatore; la corrispondenza con gli attributi XML si regge sulla coerenza
  dei valori con le descrizioni.

## `Assets/Runes/Runes.xml`
- [Verificato] XML binario: dopo 8 byte di intestazione, a `8 + primo u32`, stringhe UTF-16LE terminate da zero; ogni
  elemento è il suo nome seguito da coppie nome/valore (valore vuoto = stringa nulla). Il file contiene due copie
  identiche dell'insieme (radice `Runes` ripetuta), si legge la prima. Lettore: `tools/rune_data.py`.
- Elementi: 15 `Base` (codici 0-9, A-E), 10 `Modifier` (0-9), 13 `Power` (0-9, A-C) e 150 `BaseModifier`
  (15 × 10, solo icona e nome). Attributi `Base`/`Power`: `code`, `guard`, `level`, `location`, `diff_add`,
  `diff_mult`, `data`, `position`/`text`; `Modifier`: `data_add`, `data_mult`, `power_add`, `power_mult`.
- Basi (dato con modificatore 0): 0 e 1 Pugnali/Spade +1/+2 al danno se almeno 3; 2-4 Morale, Battaglia, Astuzia
  +3; 5-8 maestria Aria, Terra, Fuoco, Acqua +3; 9 Asce +3 al danno se almeno 6; A Bastoni +1 alle quattro
  maestrie; B Sfere +1 a tutti i mana quando l'avversario lancia; C Musica +1 a tutti i mana con 4 o 5 gemme;
  D Gioielli +2 per riserva piena (danno almeno 3); E Scudi rimandano fino a 1 danno se i danni subiti sono almeno 6.
- Poteri: 0-3 mana all'inizio (Fuoco, Terra, Aria, Acqua, +2); 4 Troll +8 vita massima; 5-8 resistenza +4%
  (Acqua, Terra, Aria, Fuoco); 9 Veleno e A Malattia, 20% a ogni danno; B Avidità +20 oro e C Vita +20 XP alla vittoria.

## Verifica
- `tests/test_board.cpp`: formula con tabella costruita a mano e script minimo.
- `build/check_runes.exe` (usa i file originali in `analysis/`): lettura della tabella, valori dei 10 modificatori,
  1950 combinazioni base × modificatore × potere senza errori di script e effetti di base e potere confrontati con
  le descrizioni del gioco.
- `tests/replay_board.cpp` carica le rune se il codice `J...` compare in una riga `I` o sulla riga di comando
  (`giocatore:J254`) e definisce `EPOI` e `EDIS` (durata 6, 4 copie) per i poteri 9 e A.
- Non ricostruiti: creazione e fusione delle rune (`cSelectRuneMenu`), `OnUseMana`, effetti grafici.

## Verifica in gioco (2026-12-06)
Metodo: `tools/pcsx2_trace_effects.py --rune SLOT:CODICE:DOPO_PASSI` sostituisce in memoria il codice dei quattro
oggetti equipaggiati dall'eroe (record da 0x28 byte della tabella oggetti, primi 4 byte) con quello di una runa dopo 2
passi; il gioco accetta le rune senza errori. A fine prova i codici originali sono stati riscritti (nessun
salvataggio). Registrazione `analysis/board_runes.txt` (non versionata): 64 passi, 80 tiri di probabilità, 10 tiri
degli script. Rune: `J929` (Asce + Goblin + Veleno), `JC3A` (Musica + Nani + Malattia), `JE98` (Scudi + Dei + Ghiaccio),
`J680` (Strade + Draghi + Fuoco).

- [Verificato] Replay con le quattro rune: **34 premi su 34 e 34 griglie su 34 uguali**, consumo dei tiri di
  probabilità esatto, turni invariati. Gli effetti `EPOI` ed `EDIS` applicati dalle rune al mostro (passi 51-52)
  compaiono nel gioco come previsto, con i tiri `PERCENTILE_CHANCE_SYNC` consumati nello stesso ordine.
- [Verificato] Prova per sottrazione (replay senza una runa alla volta): senza `J929` 1 premio diverso, senza `JC3A`
  1, senza `JE98` 4; con gli oggetti originali al posto delle rune 8. Quindi le rune del Danno (Asce), della Musica
  (+3 a tutti i mana, passo 33: 0,0,0,5 contro 3,3,3,8) e degli Scudi (danni rimandati) hanno inciso e il codice
  ricostruito le riproduce. Questo conferma anche i dati calcolati con modificatore (+4 Goblin in base e +25% al potere;
  +3 Nani in base e +50%; +3 Dei in base).
- [Verificato in gioco, 2026-12-07] `J680` (maestria di Terra +7): registrazione `analysis/board_j680.txt`
  (`--rune 0:J680:2`, linee costruite con `pcsx2_cursor.py --cell/--set`). Abilità di Terra dell'eroe 11, con la runa 18
  (bonus percentuale 46% → 63%). Linea da 5 di terra senza runa: mana di terra 0 → 8 (previsto 8); con `J680`: 8 → 17,
  cioè +9 (previsto 9). Il replay coincide (2 premi su 2) e per sottrazione (senza la runa nella riga `I`) prevede 16
  contro 17 reale. Una linea da 3 non distingue (5 e 5); da 4 e da 5 sì.
- [Da chiarire] `OnStartBattle`, `OnVictory`, `OnEnemyCastSpell` e le resistenze non sono scattati nella prova.
- [Ipotesi] Il layout dei record in memoria resta non letto direttamente, ma i valori coerenti con il gioco
  sostengono la corrispondenza degli attributi.

## Conquista delle rune (`decomp/RuneKeeper`)
Non è un rompicapo: è una battaglia contro il Custode (battaglia di **tipo 8**). Tutto [Letto].

- La mappa (`0x00172e28`) offre «Cerca le Rune» se il luogo custodisce una runa (`location` in `Runes.xml`), l'eroe ha la
  **Forgia** (edificio 3, `+0x193`) e non ha la runa (`+0x170`). Il livello dell'eroe non conta.
- La Forgia, quando si costruisce (`cCityMenu`, `0x001059c0`), dà le tre rune comuni `UDAG`, `UCRA`, `UFIR`.
- Preparazione (`0x00166268`): il mostro `guard` al livello `level`, forzato anche oltre il suo massimo (`cMonster::vf03`),
  rinominato «Custode delle Rune», con `IRKT` (Tomo: +50% ai danni per ogni riserva di mana piena) e `IRKK` (Chiave: +5
  a ogni mana con linee da 4 o 5) al posto dei suoi oggetti di arma e corpo.
- Esito (`0x00165bc8`): se l'eroe vince, la runa si aggiunge e compare `[RUNE_SUCCESS]`.
- [Da chiarire] Il significato del campo `+0x248` del mostro, impostato per il Custode.

Prova: `build/play_battle.exe --save SALVATAGGIO --keeper LUOGO` (un luogo inesistente elenca le 35 rune custodite).
Le 35 battaglie automatiche con l'eroe salvato terminano senza errori di script. 
- [Verificato] In gioco (2026-12-08), Custode della Runa della Terra a Skellheim, letto in memoria: nome «Custode delle
  Rune», `MZOM` livello 14, vita 74 su 84, abilità `16,0,1,4,8,0,3`, mana `4,1,1,1`, oggetti `IRKK` e `IRKT`: tutto come
  calcolato. Il campo `+0x248` vale 1. Dopo la vittoria (vita del Custode portata a 1 in memoria) `UEAR` è in fondo
  alle rune dell'eroe (da 14 a 15).
