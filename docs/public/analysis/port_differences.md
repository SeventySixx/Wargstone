# Differenze fra gioco originale e porting (2026-12-13)

Confronto con PCSX2 sullo stesso salvataggio e lettura dei richiami grafici nell'eseguibile. Le differenze trovate
sono state corrette lo stesso giorno.

## Corrette — [Verificato] in gioco
1. Tempo scaduto: toglie punti vita (base 5, ridotta dalle protezioni; `0x00110060`).
3. «Altre info» in bottega: il riquadro resta aperto (anche sotto la domanda di conferma), segue la scelta e gli altri
   tasti agiscono; cerchio lo chiude.
4. Inizio battaglia: fascia «Cominci tu» / del nemico, scritta «Avvio della partita...», barre della vita che si
   riempiono ([Ipotesi] durata dell'avvio 1,5 s e passo delle barre).
5. Turno del nemico con tempo limite: lo scudo col conto passa dalla sua parte.
6. Il conto ha sempre due cifre.
7. Cittadella: dopo un acquisto al Tempio la riga in alto a destra torna generica; dietro la domanda di addestramento
   resta quella dell'addestramento.
- Trovata durante le correzioni: in bottega ✕ non comprava né vendeva (`gp_action` intercettava il tasto).
- Inquadratura della mappa all'apertura: la telecamera sta a (512, 325) dal luogo, la mappa è disegnata 117 punti più
  in basso dentro un menu a x = -102; nel porting il luogo cade ora in (410, 442). In verticale coincide con l'emulatore;
  l'orizzontale è [Letto] (con l'eroe a Dhun-Kor la telecamera è al limite).

## Aggiunte — [Letto] nell'eseguibile
8. Vibrazione (`0x0022d988`): linee premiate, gemme che atterrano, prosciuga-mana. Non provata con un pad.
9. Fasce di battaglia da `Messages.png` (4 e 5 di un tipo, sforzo eroico, prosciuga-mana).
10. Effetto `NewTurn` al cambio di turno (`0x00114000`).
11. Attivazione di un oggetto: particella `ItemSparkle` e scia (`0x00114688`).
12. Mappa: particella e scritta per rendita e ribellione; il messaggio di rivolta ha ora titolo e testo del gioco
    (`0x0016bc20`, `0x0018de18`).

Delle aggiunte non sono state confrontate con l'emulatore le fasce, `NewTurn`, gli oggetti e gli avvisi sulla mappa.

## Non erano differenze
2. Menu START sulla mappa: anche l'originale si apre su «Esci dal gioco» (la prima osservazione era sbagliata).
- Elenco missioni: con una sola missione anche il gioco apre subito la scheda.

## Non ancora confrontati
Menu principale e sue schermate, creazione dell'eroe, missioni e dialoghi, viaggio, incontri, cattura, fine battaglia,
taverna, assedio.

## Coincidono
Bottega (compra e vendi), le nove schede dell'eroe, Tempio, cittadella, menu città, elenco delle cavalcature, domanda
di addestramento, impostazioni, pausa e abbandono in battaglia, elenco degli incantesimi in battaglia.

`ControlsMenu`, `HelpAndOptionsMenu`, `HowToPlayMenu`, `ManageHeroMenu`, `UnlockMenu` non sono nominati
dall'eseguibile PS2: non mancano.

## Secondo giro (2026-12-13): corretto

Confronto con PCSX2 (menu principale, creazione ed eliminazione dell'eroe, record, impostazioni, sfida a due, schede
dell'eroe, viaggio, incontro, missioni, battaglia, vittoria, sconfitta, bottega) e ricerca dei testi e delle immagini
che l'eseguibile usa e il porting mai.

| # | Differenza | Origine | Verifica |
|---|------------|---------|----------|
| 1 | Bottega: dopo l'acquisto «Equipaggiare?» | `0x0014bb80`, `0x00149fd0` | confrontata a schermo |
| 2 | Mira di un incantesimo: «Seleziona bersaglio» | `0x001110a0` | letta |
| 3 | Mossa non valida: «Mossa non consentita» e danno sul tabellone | `0x001a8dd8` | confrontata a schermo |
| 4 | L'inventario si riapre sull'ultima scheda | | vista in gioco |
| 5 | Uscendo da Multiplayer il fuoco resta lì | | confrontata a schermo |
| 6 | Icone dei turni da saltare (`img_missturn_1..5`) | `0x00114000` | porting, forzate a schermo |
| 7 | Incantesimo contrastato: cerchio e scritta | `0x00113a28`, `0x00116fc0` | porting, forzato a schermo |
| 8 | Scritta «Jolly!» | `0x001acd38` | letta |
| 9 | Ricarica nei riquadri; nell'inventario anche costi e dettaglio dell'incantesimo | `0x00117938`, `0x00120fb8` | confrontata a schermo |
| 10 | Città di livello troppo alto: `[CITYTOOHIGH]` | `0x00135690` | letta |
| 11 | Avvisi: Bottega senza oggetti, settimo incantesimo, «Grado max.», limite di livello, «Sotto assedio!», come catturare, aiuto di assedio e custode di runa, `[PLUSNXP]` | `0x0012f958`, `0x0015b670`, `0x00100cf0`, `0x001a19e0`, `0x00128e18`, `0x00125f80`, `0x0010fa60`, `0x00141828` | letta; «Regno» confrontata a schermo |
| 12 | Barra della vita con `[LIFE_BAR_TEXT]` | | porting |

[Ipotesi] il titolo dell'aiuto del custode di runa è `[RUNEKEEPER]`.

### Non riportati
- `[STATUS_DURATION1-3]` (`0x00117938`): nel porting non c'è un comando che porti sulle icone degli effetti; per il pad
  della PS2 non è stato trovato come raggiungerle [Da chiarire].
- `[TESTCOMPLETE]` (`0x00102a68`): usato solo con l'indicatore `0x002f7518` acceso, che nel gioco normale non si è visto
  [Da chiarire].

### Coincidono
Menu principale, record, impostazioni, «Crea eroe» (tendina e scrittura del nome), «Elimina eroe», le schede
dell'eroe coi testi di aiuto, popup della città, elenco e scheda della missione, segnali della missione in mappa,
scheda dell'incontro, turno extra, fasce 4 e 5 di un tipo, vittoria, sconfitta.

### Ancora non confrontati
Taverna, compagni in città, assedio, cattura, studio e forgia fino all'esito, passaggio di livello, dialoghi e scene
illustrate, filmati, audio all'ascolto.

## Terzo giro (2026-12-13): trovate e corrette

Confronto con PCSX2 di cittadella (forgia, studio, cavalcature, abilità), taverna, assedio, una missione intera
(«Catapulta rubata»), passaggio di livello e azione rapida. Salvataggi diversi fra emulatore e porting: dove i valori
contano è indicato.

| # | Differenza (gioco → porting) | Evidenza |
|---|------------------------------|----------|
| 1 | In un luogo il gioco offre un'azione per ogni missione che ne ha una; il porting solo la prima (`Campaign::QuestAction`), e le altre missioni restano bloccate | a schermo |
| 2 | La percentuale della missione non viene mai aggiornata nella scheda dell'eroe (`active_quests[i][4..5]`): resta 0% invece di 50% | a schermo e codice |
| 3 | Riquadro della missione: difficoltà sempre «Facilissimo» (`Campaign::Status` non la calcola); il gioco dava «Medio» | codice; a schermo con livelli 30 e 29 |
| 4 | Battaglia di missione: nel gioco prima c'è la pergamena del mostro (Annulla / Combatti!), nel porting no | a schermo |
| 5 | Battaglia di missione: sotto il tabellone il nome della missione, nel porting «Battaglia» | a schermo |
| 6 | Ricompensa: titolo «Ricompensa», «Hai ricevuto:» e righe con icona nel riquadro; nel porting titolo della missione e una riga sopra il riquadro vuoto | a schermo |
| 7 | Elenco missioni col pad: si apre sempre l'offerta della prima (`0x0011bbb0` → `0x0011cf98`), nel porting solo se è unica | codice originale; a schermo |
| 8 | Taverna: all'apertura una voce è già scelta e c'è la barra di scorrimento; nel porting né l'una né l'altra (✕ non fa nulla) | a schermo |
| 9 | Pergamene delle voci di taverna e dei messaggi di missione: più grandi nel porting | a schermo |
| 10 | Avviso di inizio assedio: dietro, le barre della vita a 0 (si riempiono dopo) | a schermo; introdotto col primo giro |
| 11 | Pausa in forgia e studio: il fuoco è su «Esci dalla battaglia», nel porting su «Riprendi gioco» | a schermo (forgia) |
| 12 | Cittadella: chiuso «Studia incantesimi» resta la sua didascalia | a schermo |
| 13 | «Esci dal gioco» dalla mappa: si torna al menu principale, nel porting a «Giocatore singolo» | a schermo |
| 14 | Passaggio di livello dopo un'azione rapida: dietro c'è il menu, nel porting la battaglia finita | a schermo |
| 15 | Passaggio di livello dopo una battaglia: «Altre info» non risponde finché non si preme su o giù | porting |
| 16 | Scheda dell'eroe nel menu: il pulsante dei punti da spendere ha il «+» verde, nel porting no | a schermo |

Coincidono: popup della città, cittadella, elenco delle rune e prova di forgia, ricerca degli incantesimi, cavalcature e
battaglia di addestramento, pausa della mappa, riepilogo della vittoria, finestra delle abilità, popup e assedio (a
parte il punto 10), «Nessuna missione», elenco e scheda della missione, messaggio dopo lo scontro, riquadro della
missione (a parte il punto 3).

### Correzioni
Tutte le 16 voci sono state corrette lo stesso giorno e controllate a schermo nel porting (quelle di missione col
percorso intero di «Catapulta rubata»). Origini lette: azioni di missione `0x00172e28`; percentuale `0x00193530`,
`0x00193610`; difficoltà `OnQueryDifficulty` (evento 13, `0x0013e130`); «Annulla» sulla scheda del nemico
`0x00139740`; righe della ricompensa `0x00141828`, `0x00142028`; rotolo aperto `0x0013f258`; scheda dell'offerta
`0x0011cf98`; elenco della taverna `0x00158ac0`.

[Ipotesi] rimaste: lo stemma prima della scheda del nemico nelle battaglie di missione; la scheda anche prima delle
battaglie scritte (`QUEST_BATTLE_CUSTOM`, le lezioni iniziali); una cattura riuscita in missione vale come vittoria;
nella cattura la pausa parte da «Esci dalla battaglia» come in forgia e studio; premi e oggetti nella ricompensa (nel
gioco sono stati visti solo oro ed esperienza).

Ancora non confrontati: cattura, esito di forgia e studio, dialoghi e scene illustrate, filmati, audio all'ascolto, il
fumetto dei compagni (nel gioco le foto sono state fatte troppo tardi).

## Quarto giro (2026-12-13): eroe nuovo, dialoghi e lezioni
Percorso: eroe nuovo senza salvare, introduzione, «Riunione di famiglia», inizio di «Manichino», nello stesso ordine
nel gioco (PCSX2) e nel porting.

| # | Differenza | Correzione |
|---|---|---|
| 1 | Le lezioni di battaglia (`Q0T1`, `Q0T2`) mancavano del tutto | la battaglia esegue le funzioni di `QUEST_BATTLE_CUSTOM`: tabellone scritto, fumetto con le frecce (`cOppTuteMenu`), pannelli, barra della vita che lampeggia; alla chiusura di `Quest_T1b`/`T2b` la missione si conclude |
| 2 | «Missioni», «Movimento», «Azioni» sulla mappa non comparivano | lo stato dei suggerimenti vede le missioni dell'eroe; le missioni aprono i propri (`TUTORIAL_OPEN`) e aspettano che si chiudano |
| 3 | Schermata di dialogo diversa | luogo in alto, fasce nere, ritratti, fumetto verso chi parla, «Continua» e «Ignora» |
| 5 | A Bartonia mancava «La tua Cittadella» per un eroe nuovo | la creazione registra la città di partenza fra i luoghi presi (`0x001888c0` → `0x0018c1c0`); gli eroi già creati la ricevono all'avvio |
| 6 | Scheda del nemico prima della battaglia della lezione (errore del terzo giro) | la battaglia scritta parte subito |
| 7 | Ordine delle righe della ricompensa | quello in cui lo script li dà |
| 8 | Pausa in battaglia su «Riprendi gioco» (errore del terzo giro) | su «Esci dalla battaglia» |
| — | La Cittadella non mostrava i costi degli edifici | seconda colonna dei pulsanti (`0x001067d0`) |

La differenza 4 (△ «Ignora» che non salta il dialogo) **non esisteva**: nella prova avevo premuto cerchio invece di
triangolo.

- [Verificato in gioco] La lezione parte al primo turno dell'eroe, anche quando inizia lui. Il contatore dei turni del
  gioco in quel momento vale 1 (letto in memoria), mentre `0x00184070` chiama l'inizio turno con 0: dove l'originale
  passi 1 allo script non è stato trovato. Il porting passa `max(turno, 1)` alle funzioni di battaglia [Ipotesi].
- La scritta «Turno: 6» vista nel gioco durante la lezione è il testo lasciato da uno scontro precedente: con un
  suggerimento aperto il gioco non la aggiorna (`0x001110a0`). Non riprodotto.
- [Ipotesi] Posizione del fumetto per lo scambio verticale, per gemma e incantesimo: derivata dagli spostamenti letti;
  solo lo scambio orizzontale è misurato sullo schermo. Lo stesso vale per il punto in cui il fumetto si chiude.
- Non confrontati con il gioco: il seguito della lezione dopo la prima mossa, `Q0T2`, «Altre missioni», la Cittadella
  di un eroe nuovo.

Coincidevano già: diapositive dell'introduzione (e ✕ che le salta), offerta delle missioni, viaggio con la data,
messaggio di arrivo, menu del luogo a Siria, oggetto ricevuto, «!» sulla mappa.

## Parti ancora non confrontate (2026-12-13)
| Parte | Esito del controllo |
|---|---|
| Forgia e studio, vittoria e sconfitta | già verificati il 12 dicembre (`ui.md`, «Risultato dei minigiochi») |
| Cattura | [Letto] esito come nel porting (`0x00102a68`: «Vittoria!» col nome della creatura, «Sconfitta!» con «Riprova»/«Fatto», prigionieri o cavalcature). La schermata di gioco non è stata vista nell'emulatore |
| Banner dei compagni | implementato; non visto nel gioco: nelle battaglie provate nessun compagno dell'eroe di prova si attiva |
| Filmati | i quattro loghi sono riprodotti; non confrontati fotogramma per fotogramma |
| Audio | tutti i suoni che il gioco usa sono richiamati dal porting (i sei mai citati non li usa nemmeno il gioco, `audio.md`); volumi, tempi e musiche non confrontati all'ascolto |

Trovata durante il controllo e corretta: nell'«Azione rapida» il mostro combatte al suo livello base
([Verificato in gioco], tre casi), il porting usava il livello dell'eroe.

Nota per le prove: sulla mappa dell'emulatore il cursore si muove tenendo premuta la croce (`right*40`, `right*24`);
una pressione breve si perde.

## Mappa e salvataggio (2026-12-14)
- [Verificato] Scintille sulle mete di missione: stesso punto e colore nel gioco e nel porting con lo stesso
  salvataggio (verdi). [Letto] `0x001d9550` usa `RuinSparkle1` (blu) per le città, `0x001db108` `RuinSparkle0` (verdi)
  per gli altri luoghi; `RuinSparkle2..4` non sono nominati dall'eseguibile.
- Corretto: l'icona delle missioni nel riquadro della mappa segue il tipo della missione (`Data icon`), non quella fissa
  di `MapMenu.xml`.
- Aggiunta del porting (chiesta dall'utente): dopo ogni salvataggio riuscito compaiono per 3 secondi, a 12 punti
  dall'angolo in basso a destra e larghi 56, gli anelli `anim_shieldred` e `anim_shieldgreen` (quello verde al 62%,
  specchiato, luci sommate): versione scelta dall'utente fra i mockup. Sostituisce `CDIcon.tga`.
