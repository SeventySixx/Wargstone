# Logica delle schermate (`decomp/menus/`)

Test: `tests/test_screens.cpp`. Il disegno è di `cMenu` (`menus.md`); qui cosa mostrano le schermate e cosa fanno.

## Impianto `[Letto]`
Ogni schermata è una sottoclasse di `cSageMenu` (RTTI), oggetto statico che carica `Screens/<nome>.xml`.
Apertura `0x00213950` (non si riapre; fuoco a `gp_entry` o all'ultimo widget), chiusura `0x00213c98`. Metodi virtuali:
`vf19` apertura, `vf11(id)` pulsante, `vf18(id, voce)` tendina. `0x0034145c` vale 1 col pad: su PS2 le frecce a video
sono nascoste e valgono i tasti dorsali. `0x00218790` mostra un widget, `0x002187c8` lo nasconde e spegne.
La pila chiama `OnOpenMenu`/`OnCloseMenu` degli script (tutorial): non ancora collegati.

## Menu principale (`cMainMenu`, `0x00132440`)
`1` giocatore singolo (senza eroi apre anche la creazione), `12` multiplayer (senza eroi: avviso), `5` record,
`7` impostazioni, `0`/`100` conferma di uscita.

## Giocatore singolo (`cSinglePlayerMenu`, `0x00150ef0`, `0x001513d8`, `0x00151f00`)
`0` indietro, `1` missione (mappa), `2` azione rapida, `3` bottega, `4` crea eroe, `5` elimina (con conferma; senza più
eroi torna al menu principale), `6` scegli nemico, `7` Cittadella (solo fuori dalle città o in una città conquistata),
`10`/`11` eroe precedente e successivo, `15` passaggio di livello, `16` inventario. Un file di salvataggio rovinato
(`cHero+0x1f1`) blocca i comandi sull'eroe. Scegliendo l'eroe si prendono i livelli arretrati (`0x00189d98`) e il
pulsante dei punti compare se ce ne sono. Tendine: limite di tempo (0..4) e difficoltà (0..2), salvate subito.

## Impostazioni (`cOptionsMenu`, `0x0013bb18`, `0x0013c410`, `0x0013c638`)
I volumi valgono subito; Annulla (`0x00178038`) li riporta a com'erano. Vibrazione e salvataggio automatico si scrivono
subito e Annulla non li tocca; i suggerimenti (`cTutorialMgr+0x10`) si applicano solo con OK. «Rileggi eroi» (conferma:
rilettura della memory card e impostazioni di partenza) e i titoli di coda non compaiono dalla pausa (`0x00318e40`).

### Salvataggio automatico
`[Letto]` il 2026-12-18 (analisi statica, non ancora provata in gioco). Il flag si imposta con `0x001ebb60` e si legge
con `0x001ebb98`. Tutte le scritture trovate passano da `0x001f8b00` e quindi da `0x001ebe88` (chiamanti: salvataggio
dell'eroe `cHero::vf16` tramite `0x001f8f50`, `0x001f8ff8`, `0x001e8f30`, `0x001989a8`): a flag spento la funzione
controlla la memory card ed esce senza scrivere. Non risulta un comando di salvataggio a mano che scavalchi il flag.
- Il flag va a spento anche scegliendo «continua senza salvare» nei messaggi della memory card (`MEMCARD_CHECK`,
  `MEMCARD_BOOT_NOCARD`, errori di scrittura); `MEMCARD_CHECK` compare dopo un cambio di card e, scegliendo di salvare,
  lo riaccende.
- `[Da chiarire]` se il flag resti spento al riavvio.
- Il porting salva sempre e non mostra la scelta: su PC serve a poco e, senza salvataggio a mano, lasciata su «No»
  farebbe perdere i progressi.

## Pausa (`cPauseMenu`, `0x0013d9d8`, `0x0013dda0`)
`0` riprendi, `1` impostazioni, `2` uscita con conferma: in battaglia «abbandonare la battaglia»; sulla mappa
`[EXITGAMECONFIRM1]`, altrove `[EXITGAMECONFIRM2]`. `[Ipotesi]` i quattro oggetti controllati per dire «in battaglia»
sono `cGameMenu` e i tre rompicapo sul tabellone.
`[Verificato]` il gioco apre il menu con il fuoco sull'uscita sulla mappa, in battaglia, nella forgia e nello studio,
e su «Riprendi gioco» nella cattura (osservato una volta). Porting, su richiesta dell'utente: sempre «Riprendi gioco».

## Punti abilità (`cLevelUpMenu`, `0x0012fe68`, `0x00130030`, `0x001307c8`)
`50..56` alzano l'abilità, `60..66` la riabbassano (mai sotto il valore di apertura, rendendo i punti), `100` salva e
chiude. Pulsante attivo se i punti bastano e l'abilità è sotto il massimo. All'apertura `cHero+0x1a4 = 1`; il suono
`snd_voice_newspell` per un incantesimo nuovo non è ancora collegato.

## Tempio (`cBuyStatsMenu`, `0x001002b8`, `0x001003b8`, `0x00100838`)
`50..56` comprano un punto in cambio di oro (prezzo `(valore-1)*50+500`), con due acquisti per livello in tutto; salva
dopo ogni acquisto. `[Ipotesi]` il gioco usa per prezzo e massimo il valore con i modificatori, qui quello base.

## Cittadella (`cCityMenu`, `0x001058f0`, `0x001059c0`)
I nove pulsanti mostrano in fila gli edifici non costruiti (nome dalla tabella a `0x002c01b0`); spenti se manca oro o
l'edificio richiesto, e in questo caso un collegamento (`icon_connS`, o `icon_connL` se anche il precedente ne ha uno).
Le figure `icon_bldN` si vedono finché l'edificio non c'è. `5` forgia (accesa se costruita; oltre 250 oggetti creati
un avviso), `6` studio (torre e prigionieri), `7` addestramento (stalla e cavalcature), `8` Tempio, `1` esci.
`[Ipotesi]` nel collegamento lungo/corto la condizione è quella letta nel codice ripulito, non provata dal vivo.

## Taverna (`cTavernMenu`, `0x00158ac0`, `0x001586e8`)
Sette righe con barra di scorrimento, dalla voce meno cara; pulsante spento se l'oro non basta. Comprata la voce compare
il suo testo in `cQuestMessageMenu`. Senza voci: `[NORUMORS]`.

## Bottega (`cShopMenu`, `0x0014c170`, `0x0014b560`)
Dieci righe (le intestazioni non si premono). `1` passa da compra a vendi (titolo, etichette e `[NOITEMS_BUY/SELL]`
cambiano); col pad ogni acquisto e vendita chiede conferma. Si compra se l'oro basta e l'eroe può usare l'oggetto.

## Missioni (`cGetQuestMenu` `0x0011bbb0`, `cGetQuestConfirmMenu` `0x0011b5f0`, `cQuestInfoMenu` `0x0013e130`)
Ordine dell'elenco (`0x0011c898`): accessibili prima, importanti (`important`), poi le nuove (le riuscite hanno
`[_REPEAT_]`), per nome; in coda quelle di livello troppo alto (`[_LEVELN_]`), per livello minimo. Senza missioni, o con
quattro in corso, un avviso. La conferma mostra titolo e descrizione; OK non c'è se il livello non basta. Il riquadro
della missione in corso mostra stato, difficoltà e percentuale; «Abbandona» solo se `abandon="yes"`, con conferma.

## Compagni (`cCompanionMenu` `0x00108818`, `cDepartureMenu` `0x0010ec70`)
Scheda: nome, genere, razza, età, motto, descrizione e stato (`COMPANIONSTATUS_*`); `gp_action` è `[REMOVE]` nel gruppo,
`[ADD]` quando l'eroe è a casa del compagno, altrimenti manca. «Fuori» nomina la casa (`[CITY_*]` o `[WAYPOINT_*]`). Per
un compagno appena arrivato il titolo è `[NEWCOMPANION]` (`[Ipotesi]` `NEW1` entrato nel gruppo, `NEW0` gruppo pieno).
Congedo: il saluto `_DEPT`, o l'addio `_GBYE` all'ultimo utilizzo.

## Creazione dell'eroe (`cCreateHeroMenu`, `0x0010bf60`, `0x0010c4a0`, `0x0010c090`)
Tendina della professione, ritratti avanti e indietro, nome. Il nome proposto cambia quando cambia il sesso del ritratto
(fino a 100 tentativi per uno libero). L'eroe nasce nella città `Campaign` della professione. Annulla senza eroi torna
al menu principale. Mancano: il generatore di nomi (`0x001a4428`, file `.nam`), la tastiera a video, il limite di eroi
sulla memory card. `[Ipotesi]` il rifiuto del gioco (`0x0016d278`) è il nome già usato.

## Scelta del nemico (`cChooseOpponentMenu`, `0x00103f00`, `0x001051d0`, `0x001046d8`)
Tutti i mostri tranne `MTUT`; un boss solo se già battuto. Difficoltà dal livello `L` dell'eroe: `0` se `L >= 2*max`,
`1` se `L > max`, `2` se `L >= min`, `3` se `L >= min/2`, altrimenti `4`. All'apertura uno a caso fra quelli con
`min <= L <= max`, altrimenti il più forte. «Cattura» compare solo per un mostro che qualche eroe ha già prigioniero o
cavalcatura e che l'eroe scelto può ancora catturare. «Avversario al tuo livello» parte acceso.

## Scelte della Cittadella (`cSelectSpellMenu` `0x00148e30`, `cSelectMountMenu` `0x00142d90`, `cSelectRuneMenu` `0x00146830`)
Elenco a scorrimento di sette righe (otto per le rune); `0` annulla, `1` conferma; col pad la prima riga è già scelta.
Incantesimi: quelli dei prigionieri non ancora imparati, con la difficoltà `SPELLDIFF0..3` (soglie 250, 500, 800;
`[Ipotesi]` sul punteggio di studio); senza nulla da imparare un avviso. Cavalcature: sotto il livello 50 un avviso con i
secondi per turno e poi la battaglia di addestramento, altrimenti `[MOUNTMAXLEVEL*]`. Rune: una per tipo (base,
modifica, potenza), difficoltà `FORGEITEMS_TARGETn`; un oggetto già posseduto non si rifà (`[RUNEDUP_*]`).
`[Ipotesi]` disposizione delle righe delle rune per tipo.

## Fine della battaglia (`cVictoryMenu`, `0x00159ca0`, `0x0015b170`)
Titolo e frase secondo l'esito (`[VICTORY]`, `[DEFEAT]`, `[DRAWNBATTLE]`, `[PLAYERnWINS]`); oro ed esperienza raccolti
(in due valori col multigiocatore), premio della vittoria e bonus dell'astuzia; con un passaggio di livello compare
`[GAINEDLEVEL]` e «Continua» diventa `[LEVELUP]`, che apre i punti abilità; punteggio o nuovo record. Il calcolo dei
premi e la loro assegnazione restano alla battaglia (`BoardRewards`, `GameData`). `[Ipotesi]` disposizione dei valori
nelle righe, non confrontata dal vivo. Il rifiuto di un incantesimo oltre il limite (`[TOOMANYSPELLS*]`) manca.

## Record (`cHiScoreMenu`, `0x001d5518`)
Il codice riempie due tabelle di 20 righe (`str_rec<tabella><riga><colonna>`), ma la disposizione PS2 ha solo le prime dieci righe di quella multigiocatore. Colonne: posto, punti (`%04d`), eroe, professione, livello, avversario, data;
le colonne seguono le intestazioni del file. Riga vuota: `[NOENTRY]`. `0` torna al menu principale.

## Inventario (`cHeroDetailsMenu`, `0x001207c8`, `0x00122760`)
Nove schede scorse con `30`/`31`: oggetti, abilità, compagni, animali, cavalcature, regno, voci, vittorie, premi; ognuna
con titolo `[X]`, aiuto `[X_HELP]` e quattordici caselle. Oggetti a gruppi per posizione (`ITMLOCn_HEADING`), indossarne
uno toglie l'altro nella stessa posizione (`0x0018bbb0`); al massimo sei abilità in battaglia; un compagno apre la sua
scheda; una cavalcatura si sceglie o si toglie; una voce si fissa o si libera. `[Ipotesi]` testo delle righe di regno,
vittorie e premi e ordine delle voci fissate: non confrontati dal vivo. Mancano i riquadri «Altre info».

## Scontri e avvisi
- `cMonsterInfoMenu` (`0x00139358`, `0x00139740`): `0` combatti, `1` annulla, `2` cattura (se possibile), `3` evita (solo
  negli incontri; `[Ipotesi]` cavalcatura di livello superiore a quello del nemico). Custode di rune: `[RUNEKEEPER_HELP]`.
- `cQuestRewardMenu`: alla chiusura lo script della missione prosegue.
- `cTutorialMenu` (`0x001df558`): A chiude; l'altro tasto propone di spegnere i suggerimenti.
- `cSplashMenu`: «premi per continuare». `cCreditsMenu`: a fine storia segue `[QUEST_CONTINUE]`.

## Mappa (`cMapMenu`, `0x001337f0`, `0x00135928`) e menu del luogo (`cCampaignPopupMenu`, `0x00172e28`)
Nome e descrizione del luogo indicato; fino a quattro pulsanti delle missioni in corso (`20..23`, riquadro della
missione), `30` inventario, `15` punti abilità (solo se ce ne sono), `60` pausa. Scegliere il luogo dell'eroe apre il suo
menu (voci di `PlaceActions` più «Annulla»), un altro luogo visibile fa partire il viaggio. Il movimento del cursore, la
camera e il disegno della mappa non sono in queste classi; il tasto `31` (scorrere le missioni) manca.

## Battaglia (`cGameMenu`, `0x00110510`, `0x00110f48`, `0x00112970`)
Sopra il `BattleLoop`. `[Letta]` tasti: `0` conferma, `1` annulla, `3` aiuto, `4`/`5` incantesimi dell'eroe e del nemico,
`7` pausa; `100` abbandona con conferma; `[TURNN]` nel riquadro del turno. `[Ipotesi]` con la gemma scelta la croce indica
la vicina da scambiare. Il disegno (griglia, ritratti, barre, animazioni e tempo a disposizione) resta al porting.

## Cattura, studio e forgia (`cCaptureMenu`, `cSpellGameMenu`, `cItemGameMenu`)
Sopra `CapturePuzzle`, `SpellStudy` e `ForgePuzzle`: stesso cursore della battaglia, `100` abbandona con conferma (vale
come prova fallita). `[Ipotesi]` i testi oltre ai nomi: ritratti, obiettivi e barre restano al porting.

## Dialoghi, popup brevi e sfida a due
- `cConversationMenu` (`0x00109f88`, `0x0010a1a8`): il tasto `0` passa alla battuta seguente, `10` salta; le chiamate
  agli script del dialogo passano al chiamante. `[Ipotesi]` saltando vengono eseguite comunque.
- `cShortMessageMenu`, `cOppTuteMenu`: solo testo, li chiude il programma. `cSmallMessageMenu`: `0` chiude.
- `cHeadToHeadMenu` (`0x0011d490`, `0x0011d9f8`): è il «Multiplayer» del PS2. Due eroi diversi, limite di tempo
  (`TIMELIMIT0..4`) e handicap; `0` avvia (`StartDuel`), `999` torna. `[Da chiarire]`: in `HeadToHeadMenu.xml` il
  pulsante `0` è il triangolo con la scritta «Annulla» e `999` è START.

### Tasti dei due giocatori `[Letto]`
Stesso `0x0011dc88`, per il giocatore del pad che preme: `a` pronto, `left_bumper`/`right_bumper` eroe, `x` inventario
(`0x00120368`), `y` punti abilità (`0x0011eeb0`, solo se `0x0011ee28`: non pronto e punti da spendere). Le due
schermate lasciano attivo il solo pad di chi le apre; al ritorno (`0x0011dc20`) tornano entrambi. `0x0011e410`: a chi è
pronto spariscono frecce, «Inventario» e «Liv. Succ.». Nel codice letto `x` e i dorsali rispondono anche da pronti.

### Handicap della sfida a due `[Letto]`
`cHeadToHeadMenu::vf23` (`0x0011dc88`): ogni giocatore si dichiara pronto (`+0x80`, `+0x81`); con entrambi pronti il
limite di tempo va in `0x002faad8` e l'handicap (`+0x88`) in `0x002fab1a`. La preparazione della battaglia
(`0x00166268`), se è acceso:

- al combattente di livello più basso (`0x0016ace8`): vita in più (`+0xa4`, sommata da `0x001636d8`) = differenza di
  livello × `Level/life` della professione; a ogni abilità (`+0x68`) la differenza × 1, 0,5, 0,25 o 0,1 secondo il
  costo (`Skill`) 1, 2, 3 o oltre, arrotondata;
- al combattente con il punteggio più basso (`0x0016af68`: somma di (abilità - iniziale) × costo, meno
  4 × (livello - 1)) la differenza (`0x0016ae10`), ripartita in proporzione ad abilità × costo e divisa per il costo,
  col resto riportato all'abilità seguente.

Ricostruito in `Handicap` (`decomp/HeroProgress.cpp`). `[Ipotesi]` non confrontato con il gioco in esecuzione.

## Schermate non ricostruite
- `cMultiplayerMenu` (sala di attesa in rete) e `cMemStickMenu` (avvisi sulla memory card): servizi della piattaforma.
- `cCompanionActivationMenu`, `cSidePanelMenu`, `cStartupBackdropMenu`: disegno senza scelte, da fare con il porting.
