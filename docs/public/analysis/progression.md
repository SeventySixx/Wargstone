# Crescita dell'eroe

Codice: `decomp/HeroProgress`; dati: `Assets/Professions/*.xml` (`LoadProfessionData`).

## Professione (record da 0x174 byte, gestore `0x00178220`)
| Offset | Elemento del file | Contenuto |
|---|---|---|
| `+0x50 + N*4` | `XP levelN` | esperienza per il livello N (2..50) |
| `+0x11c` | `XP leveladd` | passo oltre il 50 |
| `+0x120` | `Start` | 7 abilità iniziali |
| `+0x13c` | `Skill` | punti per alzare di 1 ognuna delle 7 abilità |
| `+0x158` | `Start gold` | oro iniziale |
| `+0x15c` | `Level life` | vita per livello (in battaglia) |
| `+0x164` | `Spell levelN` | incantesimo di classe del livello N |

## Regole — [Letto]
- Eroe nuovo (`0x001888c0`, `0x00186a28`): livello 1, esperienza 0, vita base 50, abilità e oro dalla professione.
- Passaggio di livello (`0x00189d98`, chiamato da `cVictoryMenu::vf19`): finché il livello è sotto 50 e l'esperienza
  raggiunge la soglia successiva, +1 livello e **+4 punti abilità** (`+0x1b4`).
- Incantesimi (`0x0018a1f8`): l'elenco `+0xd0` contiene da subito tutti quelli della classe (voci da 12 byte: codice,
  `+4` negli slot, `+5` sbloccato, `+6` livello). Al livello richiesto si sbloccano ed entrano negli slot se ce ne sono
  meno di 6 (in battaglia si aggiunge quello della cavalcatura).
- Abilità (`cLevelUpMenu::vf11` `0x00130030`, `0x001307c8`): alzare di 1 costa i punti della professione; il massimo è
  `(livello + 1) * (5 - costo)` (`0x00185f08`). La schermata permette di togliere solo i punti messi dopo l'apertura
  (non ricostruito: è dell'interfaccia).

## Esperienza e oro delle missioni — [Letto]
- `QUEST_REWARD_XP` (`0x001403f0`) e `QUEST_REWARD_GOLD` (`0x0013fec8`): la schermata mostra il valore dello script;
  all'eroe va quello passato per `cHero::vf09` (`0x00193a98`, ganci `0x0f` e `0x10`), con limite 99999. Per l'esperienza
  segue subito il passaggio di livello.
- I ganci agiscono se il campo `+0x1c` del contesto di battaglia (`*0x002f5a88`) vale 1, 3 o 4; [Verificato] vale 1
  anche a battaglia finita. Fuori dalla battaglia contano solo gli oggetti indossati (compagni: solo gancio 1; effetti
  di stato: solo in battaglia).
- `IS_GAME_OVER` (`0x001c0ec8`) legge un segno che resta acceso dopo una battaglia ([Verificato] in memoria). Quindi,
  fra gli oggetti, cambiano la ricompensa solo l'Anello di rubini (`IRBR`, oro triplo) e il Branco di Gnoll (`IGPK`,
  esperienza azzerata). [Ipotesi] In una sessione senza ancora battaglie il segno è spento e `IMSE` raddoppierebbe
  l'esperienza: non ricostruito.
- Il passaggio di livello (`0x00189d98`) è chiamato anche alla fine di una battaglia (`0x0010f2c0`) e da un menu
  (`0x00152238`); azzera il campo `+0x1a4` dell'eroe ([Da chiarire] il significato).

## Altre fonti di abilità
Spunto portato dall'utente (testo generato da ChatGPT), poi controllato nel codice.
- **Tempio** (`cBuyStatsMenu`, `0x001003b8`, `0x00100838`): ogni acquisto alza di 1 un'abilità, costa
  `(v - 1) * 50 + 500` d'oro (cioè `450 + 50 v`) e conta in `+0x248`. Il pulsante è attivo se l'oro basta, `v` è sotto il
  massimo `(livello + 1) * (5 - costo)` e restano acquisti: `livello * 2 - (+0x248)` (`0x00100020`). `v` è il valore
  restituito da `0x001868e0` (con i modificatori del personaggio; [Da chiarire] quali valgano fuori dalla battaglia).
- **Premi** (`Assets/Awards/*.lua`): `OnAddAward` aggiunge abilità con `QUEST_ADD_SKILL` (`0x001c6f78`, che scrive
  direttamente in `+0x34`); `OnRemoveAward` le toglie. [Da chiarire] quando si assegnano.
- [Da chiarire] Il costo di costruzione del Tempio (1000 d'oro secondo la fonte) non è stato controllato.

## Cavalcature
- Elenco dell'eroe `+0x130` (codice del mostro e livello), indice di quella in uso `+0x1a0`. In battaglia danno abilità
  temporanee e un incantesimo (`gamedata.md`, `battle.md`).
- Addestramento nella Stalla (`cSelectMountMenu::vf11` `0x00142d90`), [Letto]: se il livello è sotto 50 parte una
  battaglia di tipo 7 contro il mostro della cavalcatura, di livello `base + livello` e senza il limite `levelto`
  (`0x00166268`, `cMonster::vf03` forzato). Il menu non chiede oro.
- Turni a tempo: `max(17 - livello, 3)` secondi (`0x00166268` scrive il valore negativo nello stato di battaglia
  `+0x30`; `0x00184798` avvia il conto, solo per il giocatore). Alla scadenza `0x001110a0` annulla la selezione e invia
  il messaggio `0x6e`; [Verificato] in gioco il turno passa.
- Vittoria (`0x00165bc8`): il livello della cavalcatura diventa quello precedente più 1. Una sconfitta non cambia nulla.
- [Verificato] In gioco (2026-12-07) la vittoria alza il livello della cavalcatura e dà anche i premi di una battaglia
  normale. L'utente ha visto +9, +3 e +1: [Ipotesi] raccolti in battaglia, premio e bonus dell'astuzia (con eroe di
  livello 30 il premio del lupo di livello 8 è ridotto a un decimo: 3-6 d'oro, 2-4 di esperienza).

## Verifica
- [Verificato] Il cavaliere delle registrazioni (livello 30, 21134 punti) è coerente con le soglie (21000 per il 30,
  22300 per il 31) e il suo elenco `+0xd0` contiene i 14 incantesimi di classe, nell'ordine del file.
- [Verificato] In gioco (2026-12-08): esperienza portata in memoria a 22299 e vinto un incontro (+11): livello 31, punti
  abilità da 0 a 4, nessun incantesimo nuovo (restano bloccati quelli di 40 e 50). Il campo `+0x1a4`, dopo la schermata,
  vale 1: [Ipotesi] segna che il passaggio è stato mostrato. [Pianificato] Vedere in gioco un incantesimo sbloccato.
- [Verificato] I conti delle abilità del cavaliere tornano (salvataggio del 2026-12-07): tolti i valori iniziali e i
  premi (`AKEL` terra +2, `ADFR` morale +2, `AMME` astuzia +4, `AKNG` morale +5) restano gradi per 125 punti; i punti
  spesi sono 112 (29 livelli per 4, meno 4 da spendere) e i 13 mancanti sono compatibili con i 6 acquisti al Tempio.
- [Verificato] Schermata del Tempio (2026-12-07, controllata dall'utente): i sette prezzi e gli acquisti rimasti (54)
  coincidono con quelli calcolati dal salvataggio.
- [Verificato] Nel salvataggio (2026-12-07) lo stesso cavaliere è al livello 30 con 21359 esperienza (fra le soglie
  21000 e 22300) e 4 punti abilità da spendere; sono sbloccati gli incantesimi fino al livello 30 e non quelli di 40 e 50.
- [Da chiarire] `0x00189d98` limita il livello a 7 se `0x001e35b8` è vero (forse una versione dimostrativa). Lo stesso
  controllo, in `0x0019fda8`, lascia passare solo le missioni marcate `demo`: [Ipotesi] forte che sia «versione demo».
