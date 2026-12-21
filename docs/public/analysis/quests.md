# Missioni

Codice: `decomp/Quests`, `decomp/QuestHost`. Prove: `build/list_quests [LUOGO]` (missioni dell'eroe salvato),
`build/play_quest [CODICE] [--lose]` (porta avanti una missione senza scrivere il salvataggio).

## Com'è fatta una missione
- 142 coppie in `Assets/Quests`: un XML (condizioni, battaglie) e uno script Lua. Classi originali: `cQuest`,
  `cQuestManager` (RTTI).
- Lo script è una macchina a stati. Il motore (`0x001a0368`) chiama: `OnInit` 0, `OnBegin` 1, `OnEnd` 2,
  `OnAbandon` 3, `OnEnterLocation` 4, `OnExecuteAction` 5, `OnCompleteAction` 6, `OnQueryAction` 8, `OnLoad` 9,
  `OnSave` 10, `OnQueryProgress` 11, `OnQueryPercentage` 12, `OnQueryDifficulty` 13, `OnCancelAction` 14. Gli eventi
  7 e 15 non vanno allo script: sono il controllo di disponibilità.
- Le conversazioni (`Assets/Conversations`) richiamano lo script con l'azione `scriptcall` (es. `CallbackConvB`).

## Disponibilità — [Letta] `0x0019fda8`
Tutte le condizioni dell'elemento `Available`: luogo; non già in corso; livello fra `minlevel` e `maxlevel`; successi
minori di `repeat` (0 = senza limite); `donequest0..2` riuscite; `notdonequest` non riuscita; `notactivequest` non in
corso; oggetto, compagni e premio richiesti o vietati. L'elenco della città (`cGetQuestMenu`, `0x0011bbb0`, evento 15)
mostra anche le missioni di livello troppo alto, segnandole, e marca quelle già riuscite.
- Nella versione demo (`0x001e35b8`) passano solo le missioni con `demo="1"`.
- [Da chiarire] l'indicatore `+0x28` del record, che se spento esclude la missione.

## Registro nel salvataggio
- Concluse (`+0xf0`): tentativi nei 16 bit bassi, successi in quelli alti (`0x0018b0e8`).
- In corso (`+0x1bc`, al massimo 4): codice e percentuale a 16 bit (`0x00193530`, `0x00193610`).
  [Letto] La percentuale è quella di `OnQueryPercentage`, riscritta all'accettazione e dopo gli eventi; la
  difficoltà del riquadro è `OnQueryDifficulty` (0..4).
- [Letto] `0x00172e28`: nel menu del luogo c'è una voce per ogni missione in corso che ha un'azione lì.
- Stato (`+0x227`): i valori di `QUEST_SAVE_INT`, in fila per le missioni in corso: un byte, o `0xff` e quattro byte
  (`0x00187cd0`). I byte successivi sono residui.

## Verifica
- [Verificato] Sul salvataggio: 55 missioni concluse; in corso `Q1D4` con stato 1, coerente con lo script (accettata,
  bersaglio da sconfiggere).
- [Verificato] In gioco (2026-12-07): l'elenco delle missioni offerte da una città coincide con quello calcolato.

## Esecuzione degli script
`QuestHost` carica lo script e raccoglie in ordine ciò che nel gioco apre una schermata.
- `QUEST_BATTLE` / `QUEST_BATTLE_NOCAPTURE` `(missione, indice, 1)`: [Letta] `0x00170d78`, `0x00166268`: il mostro è
  quello dell'elemento `Battle` di quell'indice; col terzo argomento sale al livello dell'eroe se è più basso. L'XML
  può dargli nome, abilità in più e oggetti ([Pianificato]).
- Dopo la battaglia il motore chiama `OnCompleteAction(luogo, 1 o 0)`.
- `QUEST_REWARD_XP` aggiunge subito l'esperienza (`0x001403f0`, con gli oggetti indossati e il passaggio di
  livello: `progression.md`).
- `QUEST_ADD_COMPANION`: il compagno entra attivo se ce ne sono meno di 8 attivi (`0x0018d1c0`).
- `QUEST_COMPLETE`: `OnEnd`, poi la missione passa fra le concluse (`0x00193908`).
- Delle quattro varianti di ogni battuta il giocatore testuale mostra la prima ([Da chiarire] come sceglie il gioco).

## Carne di Serpente (`Q1D4`)
Con l'eroe salvato (stato 1): Drakenburg, battaglia contro il Serpente marino di livello 30; Torre di Drong
(`WDRT`), dialogo, 150 esperienza, Drong compagno.
- [Verificato] In gioco (2026-12-07), letto in memoria durante lo scontro: il nemico è `MSSP` di livello 30 (livello
  base nel file: 15), con l'eroe al 30.
- [Verificato] In gioco (2026-12-07), confermati dall'utente anche la ricompensa di 150 esperienza e l'ingresso di Drong.

## Le altre funzioni `QUEST_*` (`decomp/QuestWorld`, `decomp/QuestHost`)
Tutto [Letto] salvo dove indicato.

| Funzione | Effetto sul salvataggio o sul gioco |
|---|---|
| `SET_VISIBILITY` / `IS_VISIBLE` | byte 7 della voce del luogo (`+0x110`), creata se manca (`0x00171b00`) |
| `SET_CITY_STATUS` | byte 6, solo se la voce c'è (`0x001ccd98`) |
| `ADD_RUIN` / `SET_RUIN_DONE` | aperte `+0x1f4`, concluse `+0x204` (le ultime 3); voce: codice, indice, volte, -1, concluse |
| `ENCOUNTER_ADD` / `GET_AT` / `REMOVE_AT` | elenco `+0x214`; la strada viene da `Assets/Encounters/*.xml` (`0x00172bf8`) |
| `ADD_ITEM`, `REWARD_ITEM`, `REMOVE_ITEM` | inventario; un oggetto non si aggiunge due volte |
| `ADD_AWARD` | `+0x140` ed esegue `OnAddAward` di `Assets/Awards`, che usa `QUEST_ADD_SKILL` (`0x001c6f78`) |
| `COMPLETE_PART` | vedi sotto |
| `ABANDON` | `OnAbandon`, conta un tentativo non riuscito (`0x00193780`) |
| `MOVE`, `CUTSCENE`, `ROLL_CREDITS` | richieste al chiamante |
| `STOP_MOVEMENT`, `UPDATE_MAP`, `TUTORIAL_*`, `SET_*_ENABLED` | nessun effetto finché non ci sono mappa e lezioni |

- [Verificato] Ordine delle 28 rovine nel gestore (indice salvato): letto in memoria su PCSX2 il 2026-12-08, coincide
  con le quattro voci del salvataggio.
- `QUEST_COMPLETE_PART(missione, luogo, numero)` (`0x001c8bc0`) scrive i tre valori in `+0x1e0`, `+0x1e4`, `+0x1e8`.
  La mappa (`cMapMenu`, `0x00133d48`), quando non ci sono finestre aperte, li legge e li azzera (`0x0018dd80`) e chiama
  `OnCompleteAction(luogo, numero)`. Da noi: `QuestHost::ResumePart`.
- Gli script usano `os.time` (`QS02`): il nostro host fornisce solo quella funzione.

- [Letto] Anche l'esito di una battaglia di missione (tipo 1) passa dagli stessi campi (`0x00165bc8`).

## Prova di tutte le missioni
`build/check_quests.exe` (dalla radice) porta ciascuna missione dall'accettazione alla conclusione, vincendo ogni
scontro, con tutti i compagni o nessuno e la data che avanza: 142 concluse su 142, nessun errore di script.
Non prova i rami di sconfitta e le scelte alternative, e non confronta il risultato con il gioco.

## Battaglia di missione — [Letto] `0x00166268`, tipo 1
L'elemento `Battle` (record di 0x40 byte) scelto dall'indice di `QUEST_BATTLE`. Sul mostro copiato, nell'ordine:
nome; `Add` delle sette abilità; `Add level` (+0x54, +0xbc, +0xc0); `Add life` (+0x84); `Item` nel posto del suo tipo;
`Spell` in coda. Poi, se lo script lo chiede e il mostro è sotto il livello dell'eroe, `cMonster::vf03` (`0x0019af28`),
che conta la crescita dal livello base: le modifiche restano.
- 155 elementi `Battle`, 63 con modifiche oltre al nome (54 missioni). Cinque hanno il mostro vuoto, in missioni che
  non avviano battaglie; le altre 150 si giocano senza errori (`play_battle --quest CODICE [--battle N] [--scale]`).
- [Verificato] In gioco (2026-12-08), `Q2I0` con eroe di livello 31: `MMIK` «Arik» di livello 31, vita 190, abilità
  10/20/2/10/48/9/13, `IDHE` al posto dell'elmo, `IGAX`, incantesimi `SCHG`, `SBRA`, `SFRZ`: tutto come calcolato.
  Eroe primo a muovere (astuzia 12 contro 9), posizione 0 e contatore 1 in attesa della mossa.
