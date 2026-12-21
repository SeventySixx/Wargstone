# Schermate

Analisi del 2026-12-08. Primo caso: la battaglia.

## Descritto nei dati
- `Assets/Screens/ps2/*.xml` (e le versioni `_Wide`): tela virtuale 1024x768, elementi `Icon`, `String`, `Button`,
  `Pad` (zone selezionabili) con posizione e grafica. I file omonimi fuori da `ps2/` sono quasi tutti vuoti.
- `Assets/ps2/Assets.xml`: `Bitmap` (file), `BitmapImage` (ritaglio), `Animation`, `Font`, `Sound`, `UserGraphic`.
- Le immagini in `Assets/Skin/ps2/` sostituiscono quelle di `Assets/Skin/` ([Ipotesi]).

## Disegnato dal codice
`UserGraphic` è una zona disegnata da una funzione: 35 richiami, registrati in `0x0023b978`. Nella battaglia:

| Grafica | Funzione | Cosa |
|---|---|---|
| `img_grid` | `0x001a86b8` -> `0x001ad920` (1720 byte) | tabellone |
| `img_gamechar0/1` | `0x001a2a28` (6476 byte) | pannello del combattente |
| `img_psys`, `img_tmsg`, `img_pmsg` | `0x0010f190` e vicine | particelle e messaggi |

## Tabellone — [Letto] `0x001ad920`
Celle di 50 pixel dal punto di `icon_grid` (312, 196); gemme di 48 pixel con rientro 1, ritagliate da
`Skin_Gems_Grid` (71x71, passo 72: riga 0 gemme 1-7, riga 1 jolly 8-14; teschio rosso 100x100 disegnato a 68,
animato, da y 288). La riga 0 della griglia sta sopra lo schermo. Non ricostruiti: sfavillio dei jolly,
spostamenti durante le animazioni.

### Cursore — [Letto] `0x001ad920`
- Sulla cella col byte `+4` diverso da zero (celle a `griglia + colonna*72 + riga*8`): anello `Skin_Battle_Misc`
  (220, 74) 128x128, disegnato 88x88 a (x-19, y-19), con (x, y) l'angolo della cella più 1.
- Ruota di 1,05 radianti al secondo (`0x001a9d00`); negli stati 1 e 6 al doppio e moltiplicato per rosso,
  verde e blu che rimbalzano fra 50 e 240 (partono da 145, 60, 230 con passi -2, 5, -5 per fotogramma). Verde e blu
  sono in controfase, da cui il passaggio verde-blu ([Ipotesi] l'ordine dei canali, 0xAARRGGBB).
- Se il combattente di turno ha `+0x11` a zero l'anello è grigio e trasparente.
- Freccia (480, 0) 32x32 con una gemma scelta, ruotata di direzione*90 gradi: 0 su (x+20, y-32), 1 sinistra
  (x-32, y+20), 2 giù (x+20, y+72), 3 destra (x+72, y+20). Stato a `0x002f9098`: `+0x10c` stato, `+0x121` scelta,
  `+0x134` direzione.
- [Verificato] In gioco (2026-12-09): gemma scelta = stato 1; l'anello gira più veloce e sfuma fra verde brillante e blu
  (tre canali che moltiplicano il verde). Nessuna freccia: `+0x121` restava 0. [Da chiarire] quando compare.
- [Verificato] (2026-12-09) Watchpoint in scrittura su `+0x121` (`0x002f91b9`) durante la scelta di una gemma e uno
  scambio in una battaglia normale: 0 scritture, la freccia non compare. [Ipotesi] resta per il tutorial o per
  codice mai usato; non controllato in una partita nuova.
- [Verificato] Il colore calcolato così (moltiplicazione, 255 = invariato) coincide a occhio con il gioco.
- [Letto] Copia ingrandita dell'anello (2026-12-09): `cGameMenu::vf23` (`0x00112970`, conferma). Nello stato 0 (`case 0`)
  imposta lo stato 1 (`+0x10c`), calcola il centro della cella con `0x001ad8a8` (x = colonna*50+25, y = riga*50-25,
  relativi alla griglia) e chiama `0x001b1c78(effetti, "SpellSelectGem0", x, y)` (stringa UTF-16 a `0x002d4f88`).
  Nello stato 1 (annulla) imposta lo stato 0 e avvia `SpellDeselectGem` (`0x002d4fa8`). Il gestore delle direzioni
  `cGameMenu::vf24` (`0x00112220`): in stato 1 una direzione chiama `0x001d4658(col, riga, col2, riga2)` (scambio)
  e riporta lo stato a 0.
- [Verificato] I dati sono in `Assets/Effects/SpellSelectGem0.xml` e `SpellDeselectGem.xml` (`tools/xml_binary.py`):
  `Skin_Battle_Misc` (220,74) 128x128, 0,7 s lineari. Selezione: da 128 a 256 punti (da -64 a -128), trasparenza 0,8 → 0,
  rotazione 0 → 1,05 rad. Annullamento: l'inverso (256 → 128, 0 → 0,8) con rotazione fino a 2,1. Non passa da
  `0x00223cc8`/`0x00223ea8` con quel ritaglio (breakpoint mai scattati): lo disegna il sistema degli effetti.
- Ricostruito in `tools/battle_screen.py` solo `SpellSelectGem0`, ripetuto ogni 1,5 s con lo stato a 1; `SpellDeselectGem`
  non ricostruito. [Verificato] (2026-12-09, a occhio) l'anello ingrandito è centrato sulla cella; [Da chiarire] il verso di rotazione
  dell'effetto (preso come quello dell'anello), non confrontato con una cattura.

## Pannello del combattente — [Letto] `0x001a2a28`
Chiamato per lato (0 sinistra, 1 destra) con l'angolo di `icon_gamechar0/1`: (50, 50) e (724, 50). Le posizioni sotto
sono relative a quell'angolo; la cornice fa parte del fondo.

| Cosa | Dove | Origine |
|---|---|---|
| Nome, classe (solo eroe), `[LEVEL_N]` | verso il centro: x+255 allineato a sinistra, o x-8 a destra | |
| Ritratto 120x120 | (6, 21) | `bmp_charportrait%d`; a destra specchiato (`0x00223de8`) |
| Effetti di stato | da (9, 115), 4 per riga, passo 26, righe verso l'alto, al massimo 16 | `StatusEffects`, 15x15, pulsa fra 17 e 31 |
| Barra della vita | (5, 0), larga vita*242/massimo, alta 19; testo `[LIFE_BAR_TEXT]` centrato a (127, -4) | `Skin_Battle_Misc` (0, 59) |
| Mana, 4 colonne | x 133+30i, base y 97, alte al massimo 76; numero a (144+30i, 120) | `Skin_Battle_Misc`: capienza (21i, 0), contenuto (84+21i, 0) |
| Oro ed esperienza | x+285 (o x-38), y 79 e 108 | `font_gold`, `font_xp` |
| Oggetti 2x2, 48x48 | (70, 153), passo 62 | `Items`, 50x50, 10 per riga |
| Quattro percentuali | x 11+60i, y 279 | `Skin_Dialogs_Character` (276+35i, 193) |
| Incantesimi | righe da y 322, passo 50, x 12, 228x42 | `Skin_Dialogs_Character` (95, 302) lanciabile, (95, 378) no |
| Costi | icone a x 21+55e, y+25; numeri a x 41+55e, y+18 | `Skin_Dialogs_Character` (494, 193+19e) |

- Personaggio: vita mostrata `+0x14`, mana mostrato `+0x18..0x24`, esperienza `+0x10`, oro `+0x28`, capienza del mana
  `+0x70..0x7c`, oggetti `+0x88`. [Ipotesi] `+0x14..0x28` sono i valori animati, distinti da quelli usati dalle regole
  (`+0x5c` vita, `+0x60` mana).
- [Verificato] In memoria (2026-12-09): nome a `+0x04`, percorso del ritratto a `+0x08`, indice della professione a
  `+0x1ac`; `+0x14..0x24` coincidevano con `+0x5c..0x6c` a bocce ferme.
- Combattente (0xa8 byte): umano `+0x10`, incantesimi `+0x28`, ricarica totale `+0x38` e residua `+0x48`, effetti
  `+0x58`, percentuali `+0x84` ([Ipotesi] le resistenze).
- Un incantesimo è acceso solo per il giocatore umano di turno, con mana sufficiente; in ricarica ha una barra che si
  riempie e la clessidra `img_hourglass`.
- Per il giocatore umano i costi passano da `0x001a0948`: un incantesimo che non è fra i suoi (`+0xd0`) costa la metà in
  più.
- La funzione disegna anche l'alone di selezione del controller (`Skin_Battle_Misc` (0, 206)), non riprodotto.

## Intorno al tabellone
- Segnalino del turno — [Letto] `0x00114000`: `icon_turnmarker1` (`anim_shieldglow`, 128x128, 6 fotogrammi da 150 ms)
  a (393, 72) per il giocatore 0 e (506, 72) per il giocatore 1; al centro `icon_turnmarker2` (32x32, 9 fotogrammi da
  90 ms), verde o rosso, a (441, 120) o (554, 120). Al cambio di turno parte anche `NewTurn`.
- La stessa funzione mette in `icon_missturn0/1` il numero di turni da saltare.
- Titolo (`str_battlename`) — [Letto] `0x00110918`: per tipo di scontro `[ENCOUNTER]`, `[SIEGE]`, `[CAPTURERUNE]`,
  `[TRAINMOUNTS]`, `[MPBATTLE]`, `[TUTORIAL]`; le missioni usano il proprio nome. Sotto, `[TURNN]` col turno.

## 16:9 (D-011)
Il gioco prevede schermi più larghi di 4:3, ma non nel codice PS2 che disegna la battaglia.

- [Letto] `0x00223068` imposta una di 17 modalità (`0x0032dfb8+0x58`), con le larghezze nei gestori da `0x002ea7d0`:
  fra queste 1228x768 (modalità 11) e 1366x768 (12), oltre a 640x480, 720x480, 800x600, 1024x768, 1280x720...
  `0x002235a0` restituisce 2 (modalità 1, 7, 12, 16) o 3 (8, 11, 13, 15, 17) per le modalità larghe, 0 per le altre.
  Con 2 o 3 `cOppTuteMenu::vf24` (`0x0013b718`) sceglie `GameMenu_Wide` invece di `GameMenu`; i testi e le posizioni
  passano per un correttivo (`0x0022de00`, offset di -102 per la tela da 1228).
- [Letto] Né `0x001a2a28` (pannelli) né `0x001ad920` (tabellone) provano la modalità: il passo delle celle (50) e le
  misure delle gemme (48) sono fisse. Il tabellone da 584 dei dati larghi (celle da 73) non è quindi ottenibile da
  questo codice. [Ipotesi] Il motore PC lo ingrandiva di 73/50: le righe del fondo largo cadono ogni 73 punti e le
  gemme da 71 pixel combaciano.
- [Verificato] `tools/battle_screen.py --wide` (`analysis/ui/battle_wide.html`) compone la battaglia larga dai dati:
  fondo `Skin_WideBackdrop_Battle` a x 102 (1024 logici), fasce `Skin_SidePanel_Battle` (immagine 128x512 salvata,
  256x1024 logica) a 0 e 1125, tabellone a (317, 86) con celle da 73, titolo a (358, 38), turno a (402, 692). Fasce e
  fondo si raccordano senza stacchi e le gemme cadono sulle righe del fondo.
- [Ipotesi] Pannelli larghi (`wide_panel`, relative a x 50 o 928, y 50; stessa disposizione sui due lati): il fondo
  largo disegna già, in `Skin_WideBackdrop_Battle`, fascia del nome (y 50-75), barra della vita (2, 27, 244x18; il testo
  nel riquadro `icon_enemylifepts` a y 75), riquadro del ritratto 156x156 a (92, 52), quattro caselle degli oggetti da
  37 a (2|45, 127|170), icone di oro e punti al centro di x 42 (y 67 e 93) e quattro pallini del mana a x 90, y 227 +
  25 i. Le posizioni sono misurate sul fondo; ritaglio e scala delle barre orizzontali del mana (`Skin_Battle_Misc`
  a (203 + 59 i, 462|477), 57x14), numeri, griglia 2x2 delle resistenze, effetti di stato sopra il ritratto e
  nome/livello nella fascia sono scelte mie. La classe del combattente non ha un posto dedotto. Gli incantesimi
  restano come in 4:3 (le righe coincidono con le caselle del fondo).
- [Da chiarire] Segnalino del turno nella disposizione larga.
- Schermate senza versione larga: le versioni 4:3 di `CaptureMenu`, `ItemGameMenu`, `SpellGameMenu` e `CreditsMenu`
  mettono icone di fascia a x -102 (fuori dai 1024, in `img_sidepanel*`) e `SidePanels.xml` ha `img_sidepanel_l/r`
  (176x768 a x -74): [Ipotesi] il margine delle schermate 4:3 in finestre più larghe è riempito da questi bordi.
- [Letto] `SidePanels.xml` (menu da 1228, `draw="off"`): `img_sidepanel_l` a x -176 e `img_sidepanel_r` a 1024 (virtuali),
  176x768 ciascuna, cioè i margini di una tela da 1366. [Verificato] Sul disco `Skin_SidePanel` è però di 128 punti
  logici (due pilastri da 48 e uno scudo): i ritagli da 176 non ci stanno, l'arte completa non è nella versione PS2.
- [Pianificato] Anteprima a 1366x768 (`tools/battle_screen.py --pillarbox`, `analysis/ui/battle_1366.html`): battaglia
  4:3 verificata al centro (margini da 171) e bordi con il pilastro ripetuto. È una scelta di progetto, non del gioco.
- Sulla PS2 il 16:9 è un semplice stiramento dell'immagine (osservazione dell'utente).
- [Verificato] Inventario del materiale largo nei dati PS2 (2026-12-17):
  - Layout: solo quattro schermate hanno una versione `_Wide`: `GameMenu_Wide` (battaglia), `CaptureMenu_Wide`,
    `ItemGameMenu_Wide`, `SpellGameMenu_Wide` (minigiochi). Tutte per una tela di **1228x768** (`x="-102"`, larghezza 1228,
    cioè 16:10 e non 16:9). Rispetto alla versione 4:3 cambiano il tabellone (584 invece di 424: celle da 73 invece di 50),
    i pannelli dei combattenti (a x 928 e nel margine sinistro), titolo, turno, tempi, icone dei tasti, aiuto, fasce laterali.
  - Grafica: `Skin_WideBackdrop_{Battle,Capture,Minigame}` e `Skin_SidePanel_{Battle,Capture,Minigame}` (più `Skin_SidePanel`
    generico). Le texture sono potenze di due (512x512, 128x512, ...) con contenuto a metà risoluzione: le misure vere
    sono quelle dei file XML.
  - Nessun'altra schermata ha materiale largo: menu, mappa (16 tessere `Map??`), città, taverna, bottega, scene illustrate,
    titolo, filmati sono tutti 1024x768 logici. Le schermate 4:3 di cattura e minigiochi hanno però `icon_sidepanel0/1` a
    x -102 e 1024: sono pensate per stare al centro di una tela di 1228 con i bordi ai lati.
  - Codice: 17 modalità video (`0x00223068`), di cui due larghe: 1228x768 e 1366x768 (16:9). Con 1366 il gioco userebbe
    `SidePanels.xml` (margini da 176) intorno a una schermata 4:3 centrata; l'arte da 176 non c'è nei dati PS2 (solo 128).
  - Conclusione: [Ipotesi] il motore era pensato per più rapporti d'aspetto (versione PC); la build PS2 ne conserva i
    resti (dati e controlli) ma non li usa, e in 16:9 lo schermo è semplicemente allargato dall'uscita video.

## Prova
`tools/ps2_texture.py analysis/pak analysis/png`, poi con una battaglia in PCSX2 `tools/battle_screen.py` (con `--wide` la disposizione larga):
scrive `analysis/ui/battle.html` (fondo `Skin_Backdrop_Battle`, tabellone e pannelli).
- [Verificato] In gioco (2026-12-08), 4:3, battaglia contro un lupo: fondo, gemme e posizioni coincidono.
- [Verificato] Confronto con una cattura dello schermo (2026-12-09): i due pannelli coincidono per ritratti (quello di
  destra è specchiato), barre, mana, oggetti, percentuali, icona di stato e incantesimi; `Ululato`, non proprio del
  Cavaliere, è spento e costa 9 e 12 invece di 6 e 8.
- [Verificato] Giudizio dell'utente a schermo (2026-12-09), con segnalino del turno, titolo e icone pulsanti: identica
  al gioco, a parte cursore e caratteri.
- Caratteri del gioco (`docs/FORMATS.md`). [Verificato] Ritagli ingranditi accanto alla cattura: lettere identiche e
  stesse posizioni rispetto agli elementi vicini (la cattura è spostata di circa 3 punti in alto, immagini comprese).
- Non riprodotte: le particelle.

## Effetti — `Assets/Effects` (2026-12-09)
48 file in `analysis/pak/Assets/Effects` (si leggono con `tools/xml_binary.py`), riprodotti da `tools/effects.py`
(`analysis/ui/effects.html`: tutti in ciclo, uno per riquadro).

### Formato [Verificato sui 48 file]
- `<Effect name bitmap type="oneshot" duration>` con quattro tipi di nodo: `Initialize` (418), `Animate` (265), `Child` (86), `Effect`.
- Parametri: `source_x/y/w/h` (ritaglio di `bitmap`, di solito `bmp_skin_battlemisc` = `Skin_Battle_Misc`), `dest_x/y/w/h`
  (rettangolo rispetto all'origine dell'effetto), `alpha`, `rotation` (radianti), `color_r/g/b` (moltiplicatori).
- `Animate parameter value time method`: il `time` è **assoluto** sulla durata dell'effetto; il parametro va in modo
  lineare dal punto precedente (o dal valore iniziale) a `value`. Più `Animate` sullo stesso parametro formano una spezzata.
  Metodi: `linear` 265, `discrete` 1. Dopo l'ultimo punto il valore resta.
- `Child name type time duration x y position`: `type` `effect` (64, altro file di `Effects`) o `particle` (22, file di
  `Assets/Particles`); `time` è il ritardo, `x`/`y` lo scostamento dall'origine, `position="global"`. Gli effetti con
  `bitmap=""` sono solo contenitori (`SpellFear` = `SpinBlackHole` a 0,0 s + `GrowSkull` a 0,3 s).
- [Ipotesi] segno della rotazione: positivo = antiorario, come l'anello del cursore (confermato solo da lui).

### Chi li avvia
- Codice: `0x001b1c78(effetti, nome UTF-16, x, y)` ([Letto] 5 funzioni): `SpellSelectGem0/1` e `SpellDeselectGem`
  (`0x00103a50`, `0x00112970`, `0x001138a8`, `0x0012e4c8`, `0x00154728`: la battaglia e altre schermate di scelta),
  `MoveGemAI_0/1` (`0x001aa1d8`, mossa del mostro). `SwapGem` è cercato per nome con `0x0021ca08` in `0x001138a8` e
  `0x001a8dd8` (scambio).
- Script: i `Spell*` partono dai Lua tramite le costanti `SPELLFX_*` di `Scripts/StandardConstants.lua` e
  `StandardUtilityScripts.lua` (`SPELLFX_AIR = "SpellAir"`, `FROST`, `FIREBALL`, `NECRO`, `WAR`, … 20 nomi; `Std_GetSpellFXAsset`).
  `BlueWave` è citato dagli oggetti (`Items/IM*.lua`), `SpellFireball0/1` da `StatusEffects/FireBombed.lua`.
- Mai citati da codice o script: `Grow*`, `Pulse*`, `Spin*`, `BlueExplosion`, `CyanStun`, `SpellSymbol0`,
  `SpellFireballSmall`, `SwapGemAI`: [Letto nei dati] sono figli di altri effetti (`SpellFear`, `SpellNecro`, `SpellWar`, …).

### Ricostruzione
- `tools/effects.py` compone gli effetti con i figli di tipo `effect` e li anima con CSS; i colori variabili nel tempo,
  `discrete` e le particelle non sono riprodotti (elenco accanto a ogni effetto). Controllato a occhio, anche dall'utente (2026-12-09: "sembrano loro"): forme e
  composizioni plausibili (scheletri, spirali, palle di fuoco, buco nero); [Da chiarire] tempi e posizioni al confronto col gioco.
- Particelle: vedi la sezione seguente (decodificate e riprodotte da `tools/particles.py`).

## Particelle — `Assets/Particles` (2026-12-09)
51 file `.xml` (50 letti dallo strumento standard; `NewRuin` ha un attributo spurio `0="Graphics"` sul tag `Number`, ignorato
dal gioco) e 8 texture (`Fire`, `Flare`, `Rock`, `Skull`, `Smoke`, `Sparkle`, `Star`, `Thin`). Riprodotte da
`tools/particles.py` (`analysis/ui/particles.html`, tutti gli emettitori in ciclo, simulazione in JavaScript + WebGL).
**Correzione**: i `Message*` NON sono testi che salgono (ipotesi precedente sbagliata): sono piccole raffiche di
scintille colorate (`MessageCyan`... `MessageYellow`: `Sparkle.png`, dimensione 0,1-0,2, 3-30 particelle).

### Codice [Letto]
- Caricamento `0x0020e1f8`: struttura di 0x2c8 byte per definizione, fino a 120 (`0x78`, a `sistema+0x180`, conteggio a
  `+0x17c`); tag `Particle` (`name texture radius lifetime`), `Number` (`max release interval life total`), `Graphics`
  (`blend size r g b a`), `Animation` (`size r g b a start`), `Position` (`x y z var perimeter planar planes`),
  `AnimPosition` (`x y z var start end`), `Velocity` (`x y z var planar planes`), `Shape` (`steps`), `Gravity`, `Forces`
  (`airresistance wind`); previsti ma mai usati nei dati: `Spiral`, `Circle`, `Collision`/`Plane`.
- Creazione `0x0020da70(sistema, nome, x, y)`: posizione del mondo = (x / 100, (altezza - y) / 100), y verso l'alto:
  **1 unità = 100 punti dello schermo**. `Position x y z` sono scostamenti da quel punto. `0x0020d010`: scadenza =
  ora + `lifetime` ms; `lifetime = 0` = scadenza 0 = mai (fuochi, fumi, `RuinSparkle*`: li spegne il gioco).
- Aggiornamento `0x0020bb40(dt, emettitore)`: tempo += dt; per ogni particella (età = tempo - nascita): morta se età >=
  `life`; velocità += gravità*dt; con `airresistance on` (predefinito) la velocità cala di velocità*dt (senza vento) o tende
  a (0,5; 0; 0) (con `wind on`); posizione += velocità*dt; dimensione e colore: valore iniziale fino a `start`, poi
  interpolazione lineare fino a `life` verso i valori di `Animation` (`0x00209b50`/`0x00209e40`). Rilascio: se
  `interval < tempo - ultimo rilascio`: se `total` e `emessi >= total` si ferma; poi `release` tentativi, ognuno conta in
  `emessi` e nasce solo se le vive < `max` (quindi `total` è controllato una volta per raffica: può essere superato).
- Nascita: posizione = emettitore + direzione*`Position var`; velocità = `Velocity` + direzione*`Velocity var`. Direzioni:
  `0x0020aab0` sulla sfera unitaria (z uniforme, x e y sul cerchio), `0x0020ab88` dentro la sfera (raggio uniforme),
  `0x0020ac18` nei piani scelti da `planes` (cifre `!= '0'` su x, y, z), normalizzata, `0x0020ae80` quella per un raggio
  uniforme. Posizione: non planare = dentro la sfera (`perimeter on`: sulla sfera); planare = nei piani (`perimeter on`: sul
  bordo). Velocità: non planare = sempre sulla sfera; planare = nei piani con raggio uniforme.
- `AnimPosition` (`0x0020b6a0`): fra `start` e `end` (tempo dell'emettitore) la posizione dell'emettitore va, in modo lineare,
  da P a P + (x, y, z) e la varianza della posizione da `Position var` a `var`.
- Disegno `0x001e6dc8`: un quadrato per particella, centrato sulla posizione, lato = dimensione (± dimensione/2 in
  unità del mondo), texture intera, colore dei vertici = (r, g, b, a) * 255. Con `Shape steps` >= 2 si aggiungono
  `steps - 1` copie in scia: posizione - 0,04*passo*velocità, dimensione - 0,05*passo.
- `blend`: `alpha` = fusione normale, altrimenti additiva. Il vento globale è (0,5; 0; 0) (`0x0020ca28`).

### Ipotesi e limiti
- [Verificato] (2026-12-09, breakpoint su `0x0020da70` in una battaglia) a ogni gemma abbinata `0x001a9864` crea un
  emettitore `<colore>Sparkle` (`GreenSparkle`, `RedSparkle`, `YellowSparkle`, `CyanSparkle`, `OrangeSparkle`,
  `WhiteSparkle`, `PurpleSparkle`, `Wildcard`, `RedSkull`: tabella di nomi UTF-16 a `0x002e1f30`) con `(x, y)` = centro
  della cella nella tela 1024x768 (due chiamate: (437, 471) e (437, 521) = colonna 2, righe 6 e 7). Quindi gli ingressi
  di `0x0020da70` sono in punti della tela virtuale e il /100 è verso le unità delle particelle.
- Le catture dell'utente (`immagini/particle 1 - hit.jpg`, `particles 2.jpg`, fuori dal repository) mostrano che il
  «+N» è testo disegnato a parte, con un alone di scintille (bianche o verdi) sulle gemme e una scia di punti che va
  verso i pannelli; l'alone verde attorno a un «+4» (3 gemme) è largo circa 120 punti: compatibile con 3 emettitori
  `GreenSparkle` affiancati (ognuno circa 70).
- [Verificato a occhio] (2026-12-09) Scala di 100 punti per unità: ingrandendo la cattura verde (scala della cattura 1,26,
  ingrandimento 3x) le macchie più grandi misurano circa 30-40 punti virtuali e i puntini più piccoli 4-6, come la
  dimensione iniziale (`size 0.4` = 40) e finale (`Animation size 0.05` = 5) di `GreenSparkle`; il colore è il verde
  `r 0.1 g 0.9 b 0.1`. Forma e posizione delle singole particelle non confrontabili (sistema casuale, istante ignoto).
- La tela è 1024x768 con 100 punti per unità ([Verificato] sopra; la conversione di `0x0020da70` usa la dimensione dello schermo
  del gioco, che cambia con la modalità video: casi di `0x0020d150`); aspetto da confrontare con una cattura del gioco.
- [Ipotesi] colore del vertice moltiplicato per la texture senza il raddoppio della PS2; additiva = sorgente*alfa +
  destinazione. Non letti: il distruttore dell'emettitore (alla scadenza spariscono anche le particelle vive?), il
  campo `radius`, gli emettitori con `Collision`. Chi avvia le particelle: `0x0020da70` ha 22 chiamanti non analizzati
  e i figli `particle` degli effetti (`Assets/Effects`, 22: `RingCyan`, `Sparks`, `CyanExplosion`, ...).

- [Verificato in memoria] (2026-12-13) la PS2 tiene **un quarto** delle particelle scritte nei file: `max`, `release` e
  `total` delle 51 definizioni caricate (sistema `+0x180`, passo `0x2c8`; campi `+0xc0`, `+0xc4`, `+0x124`) sono divisi
  per 4, almeno 1 se non zero. `SmallSmoke` ha quindi 2 particelle vive: piccoli sbuffi, non una colonna.

## Messaggi e saette della battaglia (2026-12-09)
Tre grafiche utente a schermo intero (`Assets/ps2/Assets.xml`, tabella di registrazione in `0x0023b978`): `img_psys`
(`callback_psys` = `0x0010f190`: aggiorna e disegna tutte le particelle con `0x0020d660`), `img_pmsg` (`0x0010f200`)
e `img_tmsg` (`0x0010f250`). In battaglia (`GameMenu+0xa` = `0x002f90a2` diverso da 0) chiamano `0x00115b30` (pmsg) e
`0x00116fc0` (tmsg).

### Messaggi di testo (tmsg) — [Letto] e [Verificato] in gioco
- Lista di `GameMenu` (`0x002f9098`) a `+0x54..+0x58`, voci da `0x34` byte. `0x0010f488` (5 chiamanti, ridiretto per
  schermata) → `0x00115d10(menu, testo, colore, x1, y1, x2, y2, durata)` la riempie; `0x00116be8(menu, ora)` la aggiorna
  (toglie le scadute); `0x00116fc0` la disegna.
- Voce: `+0` tipo (0 = testo; 1..6 fasce, 7..10 oggetti con testo: non ricostruiti), `+4` testo (UTF-16), `+8` colore,
  `+0xc/+0x10` partenza, `+0x14/+0x18` arrivo (spostati per stare a 60 punti dai bordi), `+0x1c/+0x20` posizione attuale
  (x = **centro** del testo, y = alto: corretto il 2026-12-09 con la cattura `spell_ululato`), `+0x24` nascita (ms), `+0x28` fine (nascita + durata), `+0x2c`
  trasparenza 0..255, `+0x30` inizio della dissolvenza (nascita + durata/2).
- Aggiornamento: posizione = partenza + (ora - nascita)*(arrivo - partenza)/(fine - nascita); trasparenza 255 fino a
  `+0x30`, poi 255 - (ora - inizio)*255/(fine - inizio). Disegno: `0x002296e8(carattere, x, y, testo, trasparenza, 0)`.
- Colore -> carattere (`0x00116ea8`): 0 `font_msg_red`, 1 yellow, 2 green, 3 cyan, 4 purple, 5 orange, 6 white
  (`WC_Message`, 40 punti, colori r/g/b di `Font.xml`). L'immagine `WC_Message.png` è a metà risoluzione (512x128 per
  glifi fino a x 1015): va mostrata a 1024x256.
- Chi li crea in `0x001acd38` (premi delle linee), durata sempre `0xa28` = 2600 ms: «+N» (formato `0x002f60d0`, colore
  del tipo) da `(x, y)` a `(x, y + 0x50)`, cioè **scende di 80** ([Verificato]: `(487, 251) → (487, 331)`, rosso;
  `(537, 301) → (537, 381)`, verde); un testo (stringa `0x002e2378`) da `(x, y)` a `(x, y - 0x28)` e un altro
  (`0x002e2390`) da `(x, y - 0x20)` a `(x, y - 0x50)`, che salgono. `0x001a8dd8` (mossa illecita): colore 6 (bianco).
- Ricostruiti in `tools/battle_screen.py` (`messages`, `sheet_scale`): leggono la lista dalla memoria e disegnano le
  voci di tipo 0 con posizione e trasparenza attuali. [Verificato] «+4» verde con i glifi giusti.

### Saette e scie di particelle (pmsg) — [Letto] e [Verificato] in gioco
- Lista di `GameMenu` a `+0x44..+0x48`, voci da `0x228` byte, create da `0x00114808(menu, tipo, x1, y1, x2, y2, durata)`
  (wrapper `0x0010f5f8`), aggiornate da `0x00115440`, disegnate da `0x00115b30`. Voce: `+0` nome (stringa), `+4` tipo,
  `+8..+0x14` partenza e arrivo, `+0x18/+0x1c` posizione attuale, `+0x20/+0x24` nascita e fine, `+0x28` cinque spezzate da
  24 punti (x, y a 16 bit, `0x60` byte l'una), `+0x208` numero di punti, `+0x20c` cinque colori, `+0x220` prossimo
  rimescolamento, `+0x224` flag «arrivo già mostrato».
- Tipi 0..5 (`MessageRed`, `Yellow`, `Green`, `Cyan`, `Orange`, `Purple`): non hanno spezzate. A ogni frame
  `0x00115440` sposta linearmente la posizione attuale da partenza ad arrivo e crea lì la particella omonima
  (`0x0020da70`): sono le scie di puntini colorati verso il pannello.
- Tipo 6 (`Lightning`, nome a `0x002d5408`): la saetta. Punti = clamp(max(|dx|, |dy|) / 50, 3, 24) lungo il segmento;
  per ognuna delle 5 spezzate g gli estremi restano fermi e i punti intermedi sono spostati di ±(4+g) in x e ±2 in y.
  Colori (R, G, B, A) = (0xf0, 0xf0, 0xdc - 16 g, 0xff - 20 g). Ogni 60 ms i punti intermedi si rimescolano
  (x ±1, y ±(4 + g/2), cumulativo) e alla prima volta parte `MessageWhite` all'arrivo. Dura 500 ms.
- Chi le crea: `0x001a97a8`, per ogni gemma abbinata, oltre alla particella `<Colore>Sparkle`: il tipo è 0 rosso,
  1 giallo, 2 verde, 3 ciano, 4 arancione (oro), 5 viola, 6 teschio (`Lightning`); l'arrivo viene da `0x0010f680`
  (`0x001152d0`: barra del colore, oro o esperienza del pannello; il teschio va al ritratto avversario). `0x001a8dd8`
  (mossa illecita) ne crea una verso il ritratto.
- Disegno di un segmento (`0x00115800`, `bmp_skin_buttmisc` = **`Skin_Buttons_Misc`**): striscia verticale 80 punti
  d'altezza scelta dal gruppo (gruppi 0..4 → `2, 1, 1, 0, 0`: larghezza 32 da (350 + 33 v, 231), 20 da (350 + 21 v, 312),
  10 da (438 + 11 v, 312); v = variante 0..3 a caso, +1 per segmento). Altezza di destinazione `int(1,4 · lunghezza)`,
  angolo `π/2 - atan2(ay - by, ax - bx)` (positivo = antiorario), angolo in alto a sinistra
  `a + dx/2 - larghezza/2 - dx/5` e `a + dy/2 - 40 - dy/5`. Misurato con un breakpoint in `0x00115af4`:
  A = (437, 221), B = (372, 205) → posizione (402, 176), altezza 93, angolo 1,329 rad, ritaglio (449, 231) 32x80.
  [Da chiarire] il perno esatto della rotazione (nel codice è `(larghezza/2, 40)`; la resa usa il centro).
- Ricostruite in `tools/battle_screen.py` (`lightning`, `bolt_segment`) leggendo le voci vive dalla memoria. I tipi 0..5
  non sono disegnati: dipendono dal sistema di particelle, non ancora collegato alla schermata.

## Particelle vive nella schermata di battaglia (2026-12-09)
- [Letto] Sistema `0x00318e50` (+0 e +1 flag, +4 elenco di nodi: nodo +0 fine, +4 scadenza, +8 emettitore, +0xc successivo).
  Disegno `0x0020d660` → per ogni emettitore `0x0020c9a0` → `0x001e6dc8`. Emettitore: `+0` texture, `+4` prima particella,
  `+0x1c` attivo, `+0x38` dimensione e `+0x3c` r,g,b,a di riserva, `+0x50` posizione, `+0x94` nome della texture
  (es. `Sparkle.png`), `+0xa1`/`+0xa2` colore e dimensione presi dalla particella, `+0xc4` fermo, `+0xc5` fusione (0 normale,
  altrimenti additiva), `+0xc6` passi di scia. Particella (concatenata a `+0x54`): `+4` posizione (mondo), `+0x2c`
  velocità, `+0x40` dimensione, `+0x44` r,g,b,a.
- [Verificato] letto da un emettitore `GreenSparkle` appena nato: texture `Sparkle.png`, additiva, scia 2, dimensione 0,4,
  colore (0,1; 0,9; 0,1; 0,8), come nel file XML.
- Ricostruite in `tools/battle_screen.py` (`particles`): leggono gli emettitori vivi e disegnano su due tele WebGL (normale e
  additiva) con texture incorporate; mondo → schermo: x·100, 768 − y·100. [Verificato a occhio] il colore del vertice moltiplica la
  texture con il raddoppio del GS (0x80 = 1); posizione rispetto a saette e messaggi non verificata. [Verificato in gioco]
  catturata la scia `MessageYellow` verso il ritratto (12 quadrati): posizione plausibile. [Verificato a occhio] (2026-12-09) confronto sullo stesso fotogramma:
  gioco fermo con un breakpoint su `0x0020d660` (82 emettitori, 136 quadrati, abbinamento di tre stelle viola, 0,3 s dopo la nascita),
  cattura dell'utente (`immagini/sparkles.jpg`, fuori dal repository) e `battle.html` generato dalla stessa memoria: stessa
  scia di puntini viola verso l'angolo in alto a sinistra, stesso alone magenta sulle gemme, dimensioni e saturazione
  simili: il raddoppio del GS non produce un eccesso di luminosità visibile. Nella cattura si vede anche un anello rosso con
  rune attorno a una gemma (colonna 2, riga 3): secondo l'utente è il cursore del nemico (non `SpellDeselectGem`, come
  avevo ipotizzato). Vedi la sezione seguente.

## Cursore del nemico (2026-12-09)
- [Letto] `0x001aa1d8` (macchina a stati della mossa dell'IA, `griglia+0x350`): a stato 2 e flag `+0x35d` il gioco imposta
  `+0x360` = ora + 1000 e lancia, con `0x001b1c78`, `MoveGemAI_0` (`0x002e2098`) sul centro della prima cella e
  `MoveGemAI_1` (`0x002e20b0`) su quello della seconda (`0x001ad8a8`: x = colonna·50 + 25, y = riga·50 − 25). La mossa è
  nell'oggetto `0x002f5948` (singleton `0x0015c290`): `+0x2c` colonna, `+0x30` riga, `+0x34` = 0 scambio con la cella sotto,
  altrimenti con quella a destra (`0x0015c770`). Il flag riparte da 0 allo scadere (stato 3).
- Effetti (`Assets/Effects`): anello rosso di `Skin_Battle_Misc` (91, 74) 128x128 (quello del giocatore è a (220, 74)),
  ruota di 1,05 rad in 1 s; `MoveGemAI_0` sale in trasparenza da 0 a 1 in 0,5 s; `MoveGemAI_1` resta invisibile fino a 0,3 s e
  sale a 1 a 0,8 s. `SwapGemAI` (zoom dell'anello rosso, 0,7 s, come `SwapGem` per il giocatore) è lanciato da `0x001a8ebc`
  e `0x001138f0`: [Da chiarire] quando.
- [Verificato in gioco] fermato con un breakpoint durante il turno del nemico (0,62 s): celle (3, 3) e (4, 3), due anelli rossi con
  rune, come nella cattura dell'utente. Ora lo disegna `live_effects` (sezione seguente).

## Effetti vivi nella schermata di battaglia (2026-12-09)
- [Letto + Verificato] sistema degli effetti `0x002f6148` (`0x001b1500`): istanze da `0x24` byte a `+0x10..+0x14`
  (`+0` attiva, `+4` definizione, `+8` nascita in ms, `+0xc/+0x10` posizione); definizioni da `0x158` byte a `+0`/`+4` (48,
  nome UTF-16 a `+0`). Lanciati da `0x001b1c78(effetti, nome, x, y)`; la posizione è relativa alla griglia (`0x001ad8a8`: colonna·50 + 25,
  riga·50 − 25; origine dello schermo (312, 196) per le gemme). [Da chiarire] se vale per tutti gli effetti.
- Chi lancia i tre zoom (`cGameMenu::vf23` = `0x00112970`, input): stato 0 + conferma → stato 1 e `SpellSelectGem0` sul
  cursore; stato 1 → stato 0 e `SpellDeselectGem`; stato 6 con annullamento → `SpellDeselectGem`; stato 6 con conferma
  (`0x001138a8`) → `SpellSelectGem0` e `SpellSelectGem1` sulla cella (la stringa `SwapGem`/`SwapGemAI` scelta lì non viene usata
  per lanciare: i nomi `SwapGem`/`SwapGemAI` a `0x002e1da8..` sono suoni). Le due istanze di `SwapGem`/`SwapGemAI` viste in memoria sono
  residui di slot (attivo = 0).
- Dati (`Assets/Effects`): `SpellSelectGem0` (0,7 s) anello (220, 74) 128 → 256 punti, trasparenza 0,8 → 0, rotazione +1,05 rad;
  `SpellSelectGem1` (1 s) da 16 a 360 punti, trasparenza 0 → 0,9 a 0,6 s → 0, rotazione −1,5 rad; `SpellDeselectGem` (0,7 s) il contrario
  di `SpellSelectGem0`: da 256 a 128 punti, trasparenza 0 → 0,8, rotazione fino a 2,1 rad.
- `tools/effects.py::snapshot(nome, secondi, x, y)` calcola lo stato fermo di un effetto (figli compresi);
  `tools/battle_screen.py::live_effects` legge le istanze attive e lo disegna a `ora - nascita`. Sostituisce lo zoom
  ripetuto ogni 1,5 s e `enemy_cursor`. [Verificato in gioco, a occhio] fermando il gioco 0,32 s dopo il lancio: `SpellSelectGem0` e
  `SpellDeselectGem` sono anelli grandi e trasparenti centrati sulla gemma. Non provati dal vivo: `SpellSelectGem1`, `MoveGemAI_0/1` (resi prima
  con `enemy_cursor`).

## Effetti degli incantesimi nella schermata (2026-12-09)
- [Verificato in gioco] incantesimo del nemico «Ululato» (`SpellFear` sul ritratto del giocatore, `SpellAir` sul lupo): le istanze
  stanno nel sistema `0x002f6148` con la posizione relativa alla griglia (`(-196, -15)` e `(478, -15)`); ogni istanza ha un
  vettore di figli (`+0x14..+0x18`, voci da `0x18` byte: x, y **assoluti** già sommati all'origine (116, 181), stato, riferimento
  al figlio, definizione). `0x001b2510` calcola l'età come `(ora - nascita) / 1000` e quella di ogni figlio come età - ritardo.
  `SpellFear` = `SpinBlackHole` (0 s, 1,5 s) + `GrowSkull` (0,3 s, 1 s); `SpellAir` = quattro figli attorno al lupo.
- La chiamata che li lancia arriva da `0x001aa1d8` (mossa dell'IA) → script Lua → `0x001b1c78`: nome stringa `SpellFear`,
  coordinate in punti relativi (a2 = -196, a3 = -15).
- Ricostruiti senza altro codice: `live_effects` e `particles` leggono tutto dal gioco. Confronto sullo stesso fotogramma (gioco
  fermo da un breakpoint a 0,5 s dal lancio, cattura `immagini/spell_ululato.jpg`, fuori dal repository): posizione, forma e
  dimensione del teschio e del vortice coincidono entro l'errore del confronto (scala della cattura stimata dalla griglia),
  come le scintille gialle sulla riga «Ululato». Il teschio nella mia resa sembra circa il 10% più grande: [Da chiarire].
- Corretto dal confronto: il testo dei messaggi è centrato sulla x della voce (non a sinistra). La trasparenza scelta allora a
  occhio, `min(valore/128, 1)`, era **sbagliata**: vedi «Verifiche dal vivo del 2026-12-10».

## Messaggi di tipo 1..10: fasce e cerchi (2026-12-09)
- [Letto] `0x00116498(menu, tipo, x1, y1, x2, y2, durata)` aggiunge alla stessa lista dei messaggi (`GameMenu+0x54`, voci da 0x34 byte)
  una voce con testo vuoto, colore 6, nascita ora, fine ora + durata, trasparenza 255; la dissolvenza parte a metà durata
  (tipi 1..6) oppure subito (tipi 7..10). Muove e rimuove `0x00116be8` come per i testi. Disegno `0x00116fc0`, dimensioni `0x00117488`.
  Tutti usano la trasparenza della voce come colore (alfa << 24 | 0xffffff).
- Tipi 1..6 = fasce di `bmp_messages` (`English\Messages.png`; in italiano `Italian/Messages.png`, 512x512), larghe quanto il
  ritaglio e alte 100, centrate sulla posizione: 1 (0,0) 512 «Prosciuga-Mana / Mosse esaurite»; 2 (0,100) «4 di un tipo»; 3 (0,200)
  «5 di un tipo»; 4 (0,300) 244 «Comincia tu»; 5 (244,300) 268 «Comincia il nemico»; 6 (0,400) «Sforzo eroico». [Verificato] il contenuto
  guardando l'immagine italiana; il significato dei tipi 1, 2, 3 e 6 è dedotto dal testo, i loro creatori non sono stati cercati.
- Tipi 4 e 5: creati a inizio battaglia da `0x00116498(0x2f9098, 4|5, ...)` (`battle_setup`), 0x898 = 2200 ms, a seconda di chi comincia;
  posizioni da `0x00117558` (inizio) e `0x00117608` (fine), cioè (512 + scostamento, 384 + scostamento) e (512, 512) + scostamento.
- Tipi 7..10 = cerchi magici di `bmp_resistspell` (`Assets/Graphics/ResistMessage.png`, quattro da 256x256: verde (0,0), rosso (256,0),
  giallo (0,256), ciano (256,256)) per «incantesimo resistito», con il testo `[SPELLRESISTED]` («Incantesimo contrastato»)
  nel carattere dello stesso colore, centrato. Creati da `cGameMenu`/`0x00113a28` (tipo da `0x001658f8`: 7 verde, 8 rosso, 9 giallo, 10
  ciano) a (316, 380) → (336, 380) per il primo giocatore, (708, 380) → (688, 380) per l'altro, 2000 ms. Disegno: lato = 512 −
  trasparenza (da 257 a 512: cresce mentre si dissolve) e rotazione di trasparenza/255 radianti (antioraria).
- Ricostruiti in `tools/battle_screen.py` (`banner`, `resisted`). [Verificato] solo l'aspetto con voci di prova; **non** provati in gioco:
  servono un incantesimo resistito e un inizio battaglia.

## Verifiche dal vivo del 2026-12-10
Metodo: gioco fermato da un breakpoint a un istante preciso, pagina generata dalla stessa memoria, confronto sovrapposto con la
cattura della finestra (`immagini/inizio.jpg`, `resistenza.jpg`, `piu.jpg`, fuori dal repository).

### Movimento delle gemme
- [Letto] `0x001ad920` (disegno della griglia, righe 0..8) chiede per ogni cella un oggetto di movimento (`0x001a8148`) al
  gestore `*(gp-0x7258)` (`cGemMovementManager`, vettore di puntatori; `+0` colonna, `+4` riga, `+0xc` vtable) e somma i suoi
  scostamenti alla cella di arrivo, che la griglia in memoria ha già.
- Classi (nomi originali, RTTI): `cGemMovementGravity` (vtable `0x002ca0e8`) solo y nel float `+0x10`; `cGemMovementSwap`,
  `cGemMovementIllegal`, `cGemMovementManaDrain` x e y in `+0x10`, `+0x14`.
- [Verificato in gioco] la caduta a inizio battaglia (stesse gemme sfalsate). La mia resa è di poco più bassa, più nelle righe
  basse: [Ipotesi] lo schermo è indietro di pochi fotogrammi rispetto alla memoria. Scambio e prosciugamana non confrontati.
- [Da chiarire] il ramo di `0x001adba0` che sfuma le gemme sopra la griglia (non ricostruito).

### Ordine degli strati e testo del turno
- [Ipotesi, coerente con le catture] il gioco disegna i widget di `Screens/ps2/GameMenu.xml` dall'ultimo al primo: personaggi,
  griglia, saette, particelle, messaggi, segnalino del turno. Il segnalino sta quindi sopra le particelle (`turn_marker`).
- [Letto] `0x0011128c..0x001113dc`: al turno 0 la riga in basso è `[STARTINGGAME]`; con `+0x84` del menu diverso da zero il
  suggerimento `[RCLICKCANCELSPELL_GP]` ([Ipotesi] scelta del bersaglio, non visto); altrimenti `[TURNN]`.
- [Da chiarire] a inizio battaglia lo schermo mostrava 58 e 83 punti vita, la memoria 60 e 85.

### Trasparenza dei messaggi: valore/255
- [Verificato] misurato sui pixel: cerchio e testo «resistito» con valore 176 → 0,69 (errore del testo 241 contro 415 a opacità
  piena); «+3» con valore 126 → 0,49 (errore 455 contro 896 con valore/128). L'utente vede il cerchio sbiadire in modo lineare.
- Il colore arriva a `0x001f1b98` invariato (solo rosso e blu scambiati): dove venga dimezzato rispetto alla scala 0x80 del GS
  non è stato trovato. [Da chiarire] se la luminosità delle saette (`/128` in `battle_screen.py`) abbia lo stesso errore.

### Messaggi ed effetti visti dal vivo
- Tipo 5 «Comincia il nemico»: creato da (512, 384) a (512, 512), 2200 ms; grafica, grandezza e posto coincidono.
- Tipo 8 (resistenza al fuoco, «Pressione» contro il Lupo con resistenza 100 scritta in memoria): creato da (708, 380) a
  (688, 380), 2000 ms; posizione, lato e rotazione coincidono. Non visti i tipi 1, 2, 3, 6, 7, 9, 10 (e il 4).
- `SpellSelectGem0/1` e `MoveGemAI_0/1` vivi nello stesso fotogramma: coincidono con la cattura.

### Colore di saette e particelle: 255 è neutro (2026-12-10)
Cattura `immagini/saetta.jpg` (tre saette dai teschi al Lupo, 160 ms dopo la nascita), errore sui pixel fra varianti.
- [Verificato] I cinque colori di una saetta (`+0x20c`) sono ARGB: `ffdcf0f0`, `ebccf0f0`, `d7bcf0f0`, `c3acf0f0`, `af9cf0f0`
  (azzurri, sempre più trasparenti). Colore e opacità si dividono per 255: errore del tratto alto 2165, contro 2698 con la
  vecchia luminosità `/128` e 3655 in fusione additiva.
- [Verificato] Le particelle non vanno raddoppiate (errore 4395 con ×1, 12162 con ×2 su colore e opacità). Sostituisce il
  «raddoppio del GS» scritto sopra, che era un'ipotesi giudicata a occhio. `tools/particles.py` non raddoppiava già.
- [Da chiarire] Con l'opacità ×0,5 l'errore scende ancora (2440), ma spariscono i puntini visibili in gioco: ho tenuto ×1.


## Menu generici: l'albero delle finestre (2026-12-10)
`tools/menu_screen.py` ridisegna i menu aperti leggendoli dal gioco (`analysis/ui/menu.html`; `--list` elenca i widget).

- [Letto] Finestra comune in `*0x002f7264`; figli disegnati da `+0x1c` seguendo `+0x10`. È l'ordine inverso del file XML
  della schermata: ciò che nel file è ultimo (il fondo) si disegna per primo. Confermata così l'ipotesi sugli strati.
- Finestra: `+0` visibile, `+6` stato, `+8..+0xe` x, y, larghezza, altezza (relative al genitore `+0x20`, `0x00234d08`,
  `0x00234cc0`), `+0x24` testo, `+0x28` nome, `+0x60` vtable. Menu (oggetti statici, es. `GameMenu` a `0x002f9098`,
  `VictoryMenu` a `0x002fa0d0`): `+0` nome, `+4` file, `+0x10` finestra radice, `+0x24` lista dei widget (`0x00213dc0`
  cerca per nome), `+0x40` vtable.
- Disegno = voce 31 della vtable (nomi di classe originali, RTTI): `cStaticIcon` (`0x00233590`) grafica `+0x64` stesa su
  larghezza x altezza; `cStaticString` (`0x002339d8`) carattere `+0x64`, allineamento `+0x68`; `cButton` (`0x002246d0`)
  grafica per stato `+0x6c..+0x78`; `cTextButton` (`0x00233f50`) in più carattere `+0x84`, allineamento `+0x88`, y `+0x8c`;
  `cGamepadButton` (`0x0021e2a0`) icona `+0x68` larga `+0x7c`, testo `+0x74` scostato di `+0x80`, `+0x7e`.
- Grafiche e caratteri portano il proprio nome a `+0`, quello di `Assets.xml`.
- [Letto] `img_backdrop_fading` (`0x00157ef8`): `Skin_Backdrop_Standard` che appare in dissolvenza; `img_mist`
  (`0x001317b8`): due strati di quattro riquadri 1566x968 di `Mist.png` in movimento (stato in `0x002f55a8..c4`).
  Con `t` = orologio `0x002f7dbc` in secondi: primo punto `((sin(t/2)+1)*783, (cos(t/2)+1)*484)`; secondo con angolo
  `-0.7t + 3π/2`, poi `-150` e `-100`. `[Verificato]` sui valori rimasti in memoria (scarto di 2 pixel) e a occhio nelle
  Impostazioni. L'opacità sale da 0 a 255 in 1500 ms.
- [Verificato] schermata di vittoria contro `immagini/vittoria.jpg`: testi, valori, cornice, icone, pulsante e fondo
  (la nebbia è in un altro istante).
- [Ipotesi] allineamento (4 centrato, 2 a destra) e ritorno a capo; non visti stati dei pulsanti diversi dal normale,
  caselle di testo scorrevoli, liste e le altre grafiche del programma.

## Schermata dell'eroe (2026-12-10/11)
- [Letto] `cCheckBox` (`0x00225708`): grafiche per stato a `+0x6c..+0x78` (spenta) o `+0x94..+0xa0` (accesa, `+0x34` diverso
  da 0), larghe `+0x90`; testo dopo la casella, carattere `+0x84`. `cVerticalScrollbar` (`0x002323c8`): binario `+0x64`,
  frecce `+0x70`/`+0x7c`, cursore `+0x68` all'altezza `+0xb8`, lato `+0x98`.
- [Letto] Testi a più righe: l'altezza di riga è il campo a 16 bit `+6` del carattere (20 per `font_system_gray`).
- [Letto] `img_large_hero` (`0x001a20d0`, con `0x001a19e0` per l'intestazione): personaggio preso dalla mappa del singleton
  `0x002f5ad0` con la chiave `*0x002fa648`; coordinate fisse in `menu_screen.py`. Soglia del livello seguente
  `cHero::vf21` (`0x00189d00`) = professione `+0x50 + 4 * livello`.
- [Letto] `img_herodetails` (`0x0012ba10`): lista a `0x002f9318` (voci da 0x30 byte; `+0xc` = -1 per i titoli).
- [Verificato] contro `immagini/eroe.jpg`: scheda, lista, colori, caselle, barra di scorrimento, testo di aiuto.
- [Ipotesi] le abilità mostrate sono quelle base (`+0x34`): coincidono su questo eroe, ma il gioco le passa da
  `0x001868e0`, che può aggiungere bonus. Barra di selezione: altezza e opacità scelte a occhio.
- [Superato 2026-12-12] riquadro «Altre info», mappa e data sono poi stati ricostruiti e verificati: vedi le sezioni «Mappa del mondo» e «riquadri «Altre info»».

Tutte le nove pagine (2026-12-11):
- [Letto] Con il gamepad (`*0x0034145c` = 1) la riga scelta della lista usa sempre `font_system`, anche se attiva.
- [Letto] Barra di scorrimento: valore `+0x88` fra `+0x8c` e `+0x90`; freccia su `+0x70` se premuta (`+0x9a` = 0),
  altrimenti `+0x6c` se si può salire, `+0x74` se spenta; freccia giù `+0x7c` / `+0x78` / `+0x80` (premuta = 4). Il
  cursore manca se lo stato è 3 o la barra è disabilitata (byte `+1`): è il caso delle liste che stanno tutte a video.
- [Verificato] le nove pagine (oggetti, incantesimi, compagni, prigionieri, cavalcature, regno, voci, vittorie,
  ricompense) contro `immagini/eroe.jpg` ed `eroe2..9.jpg`, ridisegnate da copie della RAM prese a ogni cambio pagina.

## Mappa del mondo (2026-12-11, `tools/map_draw.py`)
- Grafiche (tabella di `0x0023b978`): `img_campaign_map` `0x001376e0`, `img_questpic` `0x001366b0`, `img_tmsg_map`
  `0x001375f0`, `img_psys` (le stesse particelle della battaglia).
- [Letto] Gestore `*0x002f5b20`: piastrelle 512×512 (`Map00..33.jpg`, `+0x84`), lista degli elementi `+0x3c`; vista
  `0x002f9620` (`+0x4c/+0x50` scorrimento). Tre passate sugli elementi visibili (byte `+6`): strade, figure e nomi,
  segnali di missione.
- [Letto] Disegni (voce 2 delle vtable): città `0x001d9c50`, incontro `0x001da4b8`, eroe `0x001daac8`, strada
  `0x001daf60`, rovina `0x001db378`, nodo `0x001db890`; ritagli da `Sites.png`, nomi con `font_quest_large`, `medium`,
  `small`, tenuti ad almeno 60 punti dai bordi. Figure animate: `0x001dbbf8` e `0x001dc108`.
- [Letto] Strade: spessori `0x002f645c..64` (1; 4,5; 4,5) e colori ARGB `0x002f6450..58`. [Verificato] per le linee
  l'alfa piena è 128 (con 150 sono opache), a differenza di testi e messaggi (255).
- [Letto] Riquadro missioni: data già composta in `0x002fa1b0` (`0x00187968`), quattro righe da personaggio `+0x1bc`.
- [Verificato] contro `immagini/mappa.jpg`: sfondo, strade, città, rovine, nodi, figure, nomi, segnali, data e missioni.
- Frecce del viaggio ricostruite (vedi in fondo); scritte volanti (`img_tmsg_map`) ricostruite (vedi in fondo); non disegnata: [Superato: scheda del nodo ricostruita, vedi in fondo] Non visti a schermo: nome del nodo indicato, strade negli stati 1 e 2. [Da chiarire] alone
  delle particelle su Drakenburg più acceso che in gioco (istanti diversi).

## Menu del luogo sulla mappa (2026-12-11)
- [Letto] `img_campaignpopup` (`0x00101880` → `0x00101fc8`): pezzi già posizionati a `0x002f81a8` (`+0x50` quanti, 0x90
  byte l'uno da `+0x54`): tipo, x, y, larghezza, altezza, `+0xf` voce scelta, `+0x10` testo. Tipi 9, 10, 11 cornice; da 0
  a 8 voci con icona. Ritagli da `bmp_skin_buttmisc`, testo `font_button`.
- [Letto] `0x001f6ba0` ha nove argomenti (l'ultimo, l'altezza di destinazione, sullo stack: il decompilatore ne mostra
  otto): la barra delle voci, alta 26, è stirata sull'altezza della voce (30).
- [Verificato] contro `immagini/città.jpg` (Bartonia, cinque voci).
- [Ipotesi] Linee: lo spessore 1 vale un pixel del GS, circa 1,6 punti del gioco; così le strade coincidono a vista.

## Bottega e testi nelle caselle (2026-12-11)
- [Letto] `img_shoplist` (`0x0014a0e8` → `0x0014f208`): dati a `0x002f9cf0`; formato delle voci nel commento di
  `shop_list` in `tools/menu_screen.py`. Righe da 26 punti, colonne fisse (nome +68, requisito +350, prezzo +720 a
  destra); icone da `bmp_items`; carattere rosso se l'eroe non può usare l'oggetto, grigio se non ha l'oro.
- [Letto] `0x0022a068` (testo in una casella): flag 4 centrato, 2 a destra, 0x10 centrato in verticale, 0x20 in basso;
  senza il flag 0x800 va a capo e tiene le righe che stanno nell'altezza. Sostituisce le ipotesi precedenti.
- [Verificato] contro `immagini/bottega.jpg` (pagina «Compra oggetti»). Non visti: pagina «Vendi», riquadro «Altre
  info», voci in rosso o in grigio. [Ipotesi] il colore rosso è dedotto dal requisito della voce; il gioco lo chiede a
  `0x0018bed0`.

## «Ottieni missioni» (2026-12-11)
- [Letto] `img_getquestlist` (`0x0011ba88` → `0x0011cc08`): dati a `0x002f9228` (prima voce, quante, scelta, voci da 0x70
  byte); righe da 21 punti, icona 20×20, scelta con un riquadro bianco. Pergamena e riquadro di dettaglio sono widget.
- [Verificato] contro `immagini/missioni.jpg` (una sola missione). [Da chiarire] nel gioco si vede una linea sottile
  sotto il titolo che qui manca (forse la giuntura fra due pezzi della pergamena).

## Pad e Cittadella (2026-12-11)
- [Letto] `0x001e9f18` aggiorna l'input: `0x00239e90` chiama `scePadRead` (`0x0025e998`) e compone in `0x00360760`
  (porta 0, record da 0x14 byte) la pressione di ogni pulsante: +4 L3, R3, Start, Select, su, giù, sinistra, destra,
  L1, R1, L2, R2, croce, quadrato, cerchio, +0x13 triangolo. [Verificato] scrivendo lì il menu risponde.
- [Verificato] Cittadella (pagina iniziale): coincide con il solo disegnatore generico. `img_citybuildeffect`
  (`0x00105748`, effetto di costruzione) non è disegnato.

## Attività della Cittadella e impostazioni (2026-12-11)
Confrontate con catture automatiche, con `menu_screen.py --ram` (salvo dove indicato).
- [Verificato] Scelta di cavalcatura, incantesimo e rune (`img_mountlist`, `img_spelllist`, `img_runelist`, tutte
  `callback_minigamelist` `0x00105768`): `0x00143ab0` (dati `0x002f9b18`) e `0x001498f8` (`0x002f9c60`) scrivono due
  colonne di testo; `0x00147ac0` (`0x002f9bb0`) una colonna con intestazioni centrate e le rune scelte in altro colore.
  [Letto] i riquadri di aiuto che le tre funzioni possono aprire accanto alla lista non sono disegnati.
- [Verificato] «Migliora abilità» e le richieste di conferma: nessun codice nuovo, salvo il ritratto.
- [Verificato] Bitmap il cui file è scelto dal programma (`bmp_listportraits`, `bmp_skin_backdrop`, `bmp_rules`): il
  percorso caricato è nella texture (grafica +0x14, bitmap +0x14, percorso a +8).
- [Verificato] Studio degli incantesimi e creazione di oggetti (`SpellGameMenu.xml`, `ItemGameMenu.xml`): disegnatore
  generico più griglia e cursore di `battle_screen.py` (`img_grid`).
- [Verificato] Addestramento (battaglia a tempo): `battle_screen.py` disegna anche `str_ltime`/`icon_ltimebg`.
- [Verificato] Menu a tendina `cDropList` (vtable `0x002cbc78`, disegno `0x00227868`): grafica per stato +0x6c..+0x78,
  voce +0x92; aperta (stato 2) testa +0x7c, voci +0x84/+0x88 alte +0xf8, fondo +0x80; visto nelle Impostazioni.
- [Letto] `0x00229b18` va a capo misurando con `0x0022cb10` (primo e ultimo segno contati a parte): ora lo fa anche
  `wrap` («Riduce di 3 le Riserve di» è 254 pixel, non 249, e va a capo come nel gioco).
- [Da chiarire] La finestra di pausa è giusta, ma sotto, in battaglia, il disegnatore dei menu non compone i pannelli
  dei combattenti (`img_gamechar*`).

## Menu principale, Bottega «Vendi» e riquadri «Altre info» (2026-12-12)
Confrontati con catture automatiche (`pcsx2_play.py`, `compare_screen.py`).
- [Verificato] Menu principale e «Giocatore singolo» (con le tendine `cDropList`): disegnatore generico, nessun codice nuovo.
  Non è disegnato `img_help_sp` (nessun effetto visibile in queste schermate).
- [Verificato] Bottega, pagina «Vendi oggetti»: come l'acquisto, nessun codice nuovo.
- [Verificato] Riquadri «Altre info» della Bottega (`0x0014f208`, dati `0x002f9cf0`, acceso da +0x64): due riquadri
  di `bmp_skin_dlgmain` fatti di tre pezzi per testa, una fascia per riga di descrizione e piede; la loro altezza è il
  nono argomento di `0x00223cc8`. Oggetto indicato: testa 140, fasce 30, posizione +0x70/+0x72, larghezza +0x74,
  colonna centrale +0x9c; oggetto già in uso: testa 130, fasce 25, posizione +0xa6/+0xa8, larghezza +0xaa, colonna +0xa0.
- [Verificato] Riquadro di aiuto delle liste della Cittadella, delle pagine dell'eroe (`0x0012ba10`, dati +0x78/+0x80) e
  dei minigiochi: fondo `bmp_skin_buttmisc` (462, 0, 50, 50) all'80%, bordo del colore fisso `0xfff0b464` (restituito da
  `0x0023cec0`), titolo a +5, righe centrate. Le pagine di eroe, regno, compagni e cavalcature coincidono; per gli
  incantesimi (`+0x4c` uguale a 1) c'è anche la riga dei costi in mana, a passi di 65 pixel.
- [Da chiarire] Nelle catture il testo di tutta l'immagine risulta più basso di circa 2 pixel rispetto alla mia pagina,
  in modo uniforme (anche per le finestre già verificate): si attribuisce al ritaglio della cattura, non alle schermate.

## Crea eroe e primo tutorial (2026-12-12)

- Campo del nome: `cEditor`, kind `0x2cbdb0`, disegno `0x002285a8` [Letto]. Sfondo a `+0x64`; col pad l'icona del cerchio (`+0x294`,
  misure `+0x298..+0x29e`) sposta il testo; testo nel buffer `+0x88`, margini `+0x78/+0x7a`, carattere `+0x80`. In modifica
  (`+6 == 2`) compare il cursore (`+0x2a0`), largo quanto l'ultimo carattere (almeno 8 px); lampeggia, qui è sempre mostrato.
  [Verificato] contro `newhero1` (campo fermo) e `namedit` (tastiera a schermo).
- Selettore di professione: `cGamepadDropList`, kind `0x2cb770`, disegno `0x0021ee30` [Letto]: come il menu a tendina
  (`0x2cbc78`) più l'icona del quadrato (`+0x114`, misure `+0x118..+0x11e`) e testo allineato in alto (flag `0x801`). Lista aperta
  con quadrato: righe `+0x98..`. [Verificato] contro `newhero1` e `newhero2`.
- Tutorial (`img_tutorial`, callback `0x001decb8` → `0x001df9a8`, dati `0x002ff9b0`) [Letto]: da `Assets\Graphics\InteractiveTutorial.png`,
  riquadro (0,246,512×186) steso a 768 e consigliera (0,0,332×245) a 412; titolo `+0x48` in `font_button`, righe `+0x4c` in
  `font_system` (spaziatura 20), «Continua» (`[PRESSCONT]`, `font_small`) con `img_gamepad_a`. Fasi in `+0x10dc`: 0 entra, 1 il testo
  compare riga per riga (alfa), 2 fermo. [Verificato] la fase 2 contro `tut1`; fasi 0/1, riquadro evidenziato (`+0x10f0`) **non** disegnati.
  Le altezze del riquadro sono in proporzione [Ipotesi] (coincidono nella cattura).
- I testi di piattaforma stanno in `Italian/ps2/PlatformText.xml`: `map_draw.all_texts()` ora cerca anche nelle sottocartelle.
- Introduzione illustrata (diapositive con sottotitolo) e altri tutorial: **non ancora ricostruiti**.

## Conversazioni e rotolo dei messaggi (2026-12-12)

- Callback registrate da `0x0023b978` con `FUN_00211f90(tabella, nome, funzione)`: elenco completo in `docs/analysis/ui.md` più sotto
  (`callback_conversationbg 0x109a10`, `openingscroll 0x13ed08`, `questreward 0x13fb40`, `rumorlist 0x158518`, `citybuildeffect 0x105748`,
  `companions 0x107b80`, `credits 0x10ea98`, `mimpics 0x139100`, `mainmenufx 0x131dc8`, `minigamelist 0x105768`, `help_* `, `mist 0x1317b8`).
- `img_conversationbg` (`0x0010b0c8`, dati `0x002f8e88`) [Letto]: sfondo `Assets\Conversations\Conv_*.jpg` (texture scelta dal programma,
  file estratto a metà risoluzione), ritratti 256 px a sinistra (0, y+256) e a destra (768, y+256, speculare), fumetto
  `SpeechBubble.png` (0,0,480×128) in (+0xc6, +0xc8) (coda a destra se +0x64 = 1), testo in `font_speech` (a +0x14,+10; righe `+0x6c`,
  pagina `+0x84`, riga corrente `+0x88`, caratteri scritti `+0x60`+1). [Verificato] su quattro battute (fumetto a sinistra e a destra, due e tre righe).
  Non disegnati: sfumature sopra/sotto e la freccia del modo 4.
- `img_openingscroll` (`0x0013f940`, dati `0x002f99c8`) [Letto]: pezzi di `Scroll.png` (ritaglio a +0xc8+8i, posizione assoluta a +0x80+8i). [Verificato] a rotolo aperto; l'apertura animata non è ricostruita. [Letto] `0x0013f258`: aperto è un pezzo solo, ritaglio logico (0,0,353×256) in (256, 229), 512×371.
- Tutorial: «Continua» ha alfa pulsante (`0x002f658c`). `pcsx2_play.py` accetta `NOME*N` (pulsante tenuto N fotogrammi): il cursore della mappa si muove solo con una pressione lunga (`right*40`).
- `img_questreward` (`0x0013fb40` → `0x00142028`, dati `0x002f9ac0`) [Letto]: voci da 0x44 byte tra +0x48 e +0x4c: fondo 24×24 `bmp_skin_dlgchar` (0x1d5,0xc1), icona (texture +0x14, ritaglio +0x28.., larga +0x38) in (+0x20,+0x24), testo (+0xc, carattere +0x10) in (+0x18,+0x1c). Il carattere passato alle funzioni di testo è l'oggetto interno, tenuto a +0x10 dal contenitore col nome (`menu_screen.font_wrapper`). [Verificato] contro `rew1`.
- Tutorial in battaglia (`btut1..4`): il riquadro evidenziato (+0x10f0, ritaglio (0,0x1b5,300×75) di `InteractiveTutorial.png`, pulsa con la scala +0x10fc) è disegnato; `menu_screen` ora disegna anche i pannelli dei combattenti (`img_gamechar0/1`), gli effetti vivi, le saette e i messaggi (`img_pmsg`) come `battle_screen`. [Verificato] scambio di gemme (`sw2`: «+3», fuoco sullo scudo). L'anello di selezione cambia colore nel tempo ([Ipotesi] di `tint_filter`): non confrontabile in un singolo fotogramma.
- `img_rumorlist` (`0x00158518` → `0x00159150`, dati `0x002fa060`) [Letto]: voci `+0x50`, prima `+0x60`, quante `+0x64`, scelta `+0x68`; riga da 26; nome a x+0x1c, prezzo (`[FREE]`/`[NGOLD]`) a x+0x140; `font_system` o `font_system_gray` se l'oro (`+0x80` dell'eroe) non basta; barra della scelta a metà opacità. [Verificato] contro `tav1`/`tav2`.
- `cDoubleTextButton` (vtable `0x002cc940`, disegno `0x00234738`, pulsanti `butt_build0..8` della Cittadella) [Letto]: sfondo come `cButton`, più due testi: nome (+0x24, carattere +0x84) a (+0x98, +0x9a) e prezzo (+0x94, carattere +0x90, rosso se non basta l'oro) a (+0x9c, +0x9e). [Verificato] contro `city2`.
- `img_help_lu` (`0x0012f938` → `0x00131318`, dati `0x002f9478`) [Letto]: riquadro di aiuto delle abilità (schermata «Guadagnare un livello»/Costo): titolo `font_button`, sottotitoli `font_system_dark`, righe `font_small` ogni 24. [Verificato] contro `bs2`. Schermata di acquisto abilità (`bs1`) coincide senza altro codice.
- Record e Multigiocatore locale coincidono senza codice nuovo; `img_large_hero2` ora ricostruita e verificata con il pad 2 virtuale (sezione «Multigiocatore locale con due pad»); `img_enemy_hero` compare nella schermata di battaglia a due [Verificato] senza codice nuovo.
- Credits: `0x0010cd08` apre `CreditsMenu` (menu a `0x002f8fc0`); `img_credits` `0x0010ea98` → `0x0010e7c8` (dati `0x002f8fc0`), non raggiunta da alcun menu: [Da chiarire] quando il gioco la mostra; `img_citybuildeffect` (`0x00105748` → `0x00107230`, dati `0x002f8bd8`) è l'animazione di costruzione (pulsazione additiva della grafica `icon_bldN`), attiva solo per ~secondi dopo una costruzione: non ricostruita.
- Strumenti: `tools/play_battle.py` (gioca mosse con scambi che formano file, teschio = tipo 5) porta una battaglia alla fine; `pcsx2_play.py` accetta `p2:` (secondo pad, nessun effetto qui) e `NOME*N`.

## Scene animate (introduzione) (2026-12-12)

- L'introduzione del primo avvio non è nell'albero delle finestre: è una `SlideShow` pilotata da dati, `Assets/CutScenes/Chap*_Intro.xml` (immagini, durate, chiavi `alpha`/`x`/`y`) più `Italian/CutScenes/Chap*_Intro.xml` (voce, carattere `font_system`, centro del testo (512, 652), righe con `time`). Esistono `Chap1..4_Intro`, `Chap4_End_good/evil` e i loghi (`Logo.xml`).
- `tools/cutscene.py NOME TEMPO_MS` ridisegna un fotogramma: aree nere (`Clear`), immagine 1024×630 che scorre da y=-118 a 0 in 27 s con dissolvenza, testo a capo centrato. [Verificato] sul fotogramma dell'introduzione (testo «Se questo è vero…»; l'istante preciso non è noto, ~15 s). [Da chiarire] colore del testo (nella cattura è crema, non bianco), icona 50×48 di fine scena (`Display` di `Image 0` senza x/y) e larghezza di a-capo (800 px [Ipotesi]). Le ultime due sono chiarite in `animations.md`, «Scene illustrate».

## Menu dei compagni e messaggio GP (2026-12-12)

- **`img_companions`** (`0x00107b80` → `0x001082a8`, dati `0x002f8c68` = menu `cCompanionActivationMenu`, vtable `0x002c7958`) [Letto]: non è un menu aperto dall'utente. È un banner animato che compare in battaglia quando lo script del compagno (`OnStartBattle`, es. `NSER.lua`) chiama `ACTIVATE_COMPANION` (`0x001bbf60`): questa aggiunge il codice di 4 caratteri all'elenco (`0x00161370` → `0x00108288`: `+0x44 + 4·n`, conteggio a `+0x64`); l'elenco si azzera con `0x00108280` a ogni battaglia (`0x00165b38`).
  - Per ogni compagno (voci da 0x2c byte a `+0x68`): `vf02` (`0x00108030`) calcola da un tempo la dissolvenza (alpha a `+0x78`, flag `+0x7c` visibile/`+0x7d` finito), con inizio a `0x1f4 + 2000·indice` ms, +500 per la fine della comparsa, +3000 inizio dissolvenza, +5000 fine; al primo istante suona `0x2d3bd8` e (per i primi 4) assegna il testo del pulsante.
  - Disegno (`0x001082a8`), per ogni compagno visibile (x a `+4`, y a `+8` della voce): pannello 0xc0×0xc0 da (0x140,0xc1) di `DAT_002f53cc`; quattro strisce 0x32×0x14 (da (0,0xe0)) di `DAT_002f53d0` a scarto (-4,+0xc0) alpha 200, (-0x1e,-0x1e) 0xfc, (-0x14,-0x14) 0xe8, (-10,-10) 0xd4; nome (record+4, carattere `DAT_002f53d8`) a (x+0x60, y-0x18); ritratto 256×256 (`+0x90` della voce) a (x+0x11, y+0x30) alpha 0x80; striscia 0x1e0×0x80 di `DAT_002f53d4` a (x+0x80, y+10); descrizione (record+0x14, `DAT_002f53dc`, riquadro 0x1b8×0x6c, flag 9) a (x+0x94, y+0x14); titolo grande (record+8, `DAT_002f53e0`, 200×200, flag 0xc) a (x-4, y+0xc0). Posizioni iniziali calcolate da `vf19` (`0x00107c00`) a partire dal rettangolo dello schermo.
  - [Verificato] (2026-12-12, partita dell'utente, eroe di prova con `NDKH`, `NSER`, `NKHA`): il banner compare solo se lo script del compagno trova il tipo di nemico giusto. Dagli script (`strings` sui `.lua`): `NDKH` Non-morti, `NDRO` Animali, `NELI` Grandi, `NFLI` Volanti, `NKHA` Macchine/Città, `NSER` Buoni, `NSUN` Minotauri, `NSUS` Non-morti e Minotauri; `NPAT` e `NWIN` non chiamano `ACTIVATE_COMPANION`. Le prove precedenti (goblin, ratto, orco, manichino) non corrispondevano. Con «Scegli nemico» contro il Cavaliere del Fato (Non-morto) il banner di Syrus Darkhunter compare subito a (100, 200).
  - Ricostruito in `menu_screen.companion_banner`; confrontato su tre fotogrammi (`cmp1..3`): coincide (nome, ritratto 128 px, fumetto con discorso, descrizione a capo in 200 px). Differenze minime: il pannello del ritratto nel gioco non ha bordo chiaro e la striscia scura dietro la descrizione è più alta (le quattro strisce hanno larghezze 200/252/232/212: [Ipotesi] che l'ultimo parametro sia la larghezza). Dissolvenza e posizione delle voci successive (+2 s ciascuna) non verificate.
- **`img_gpmessage`** (`GPMessageMenu`, solo `Screens/ps2/GPMessageMenu.xml`: tre `GamepadButton` A/X/B da 1×1 e `icon_mist`) [Verificato]: `Assets/ps2/Assets.xml` dichiara `callback_gpmessage`, ma la tabella dei callback registrati da `0x0023b978` (33 voci, `analysis/ugpairs.txt`) non contiene alcun «gpmessage»: [Ipotesi] la grafica non disegna nulla su PS2 (residuo di un'altra piattaforma). Nessun codice da ricostruire.
- `img_help_gm` (`0x0010f170` → `0x00119858`, dati `0x002f9098`) [Letto]: stesso schema del riquadro di aiuto `img_help_lu`; non catturato.
- `p2:` ha dato nessun effetto (un solo pad); Azione rapida non attiva i compagni.

## Informazioni sul mostro (2026-12-12)

- `img_mimpics` (`0x00139100` → `0x00139e90`, dati `0x002f9810`) [Verificato] contro `mon1` (schermata «Orco», incontro sulla mappa): il ritratto del mostro (texture `+0x64`, 256×256) è disegnato due volte a 350×350 sul bordo inferiore dello schermo, a sinistra com'è e a destra specchiato (corretto il 2026-12-13 sulla cattura `t3`); entra scorrendo per `+0x6c` ms dopo `+0x68` (scarto 350 → 0). Ricostruito in `menu_screen.monster_pictures`. [Da chiarire] l'ordine di sovrapposizione con i pulsanti (nel gioco il testo dei pulsanti sta sopra gli orchi).
- Pulsante «Adegua livello nemico» e lista nemici di «Scegli nemico» (`en1`): coincidono.
- Strumento: `tools/watch_companions.py` attende l'attivazione del banner (conteggio a `0x002f8c68+0x64`) e cattura fotogrammi con emulatore fermo.
- `img_help_bs` (callback `0x00100000`, un piccolo stub che chiama `0x00101320` con i dati `0x002f8100`) [Verificato] contro `ct6` (Tempio della Cittadella, «Altre info…»): è lo stesso disegno di `img_help_lu` con campi a scarti diversi; entrambe sono ora generate da `menu_screen.ability_help`.
- Cittadella completa dell'eroe di prova: «Crea oggetti» (`ct1`), «Studia incantesimi» (`ct3`) e il Tempio «Migliora abilità» (`ct4`) coincidono senza codice nuovo. `img_citybuildeffect` resta non riproducibile: la Cittadella è già tutta costruita.

## Minigiochi della Cittadella (2026-12-12, eroe di prova)

- «Studia incantesimo» (`mg1..3`): popup iniziale, tabellone, obiettivi con segni di spunta a obiettivo raggiunto: [Verificato] coincide (nessun codice nuovo).
- «Crea un oggetto» (`fg1..4`): lista rune con voce scelta in rosso, pulsante «Okay» a tre rune scelte, popup e tutorial della forgia, tabellone con incudini e martelli: [Verificato] coincide.
- «Addestra cavalcature» è una battaglia (`tm1`, Grifone) con lo scudo-conto alla rovescia del turno: [Verificato] coincide. Il pulsante nella Cittadella non era raggiungibile con la tastiera di focus nelle prove (probabilmente non disponibile o saltato dalla navigazione).
- [Da chiarire] schermate di risultato dei minigiochi (non catturate: `play_battle.py` le ha superate premendo i pulsanti).

## Titoli di coda e colore dell'introduzione (2026-12-12)

- Titoli di coda (`cCreditsMenu`, `img_credits`): [Letto] non verificato dal vivo (nessun menu li apre). Elenco voci a +0x44 (testo, tipo),
  scorrimento float a +0x54 (parte da 475, cala di 40 px/s in `vf02` 0x0010e720), disegno in `0x0010e7c8`: tipi 1 `font_button_yellow`
  (major_heading), 2 e 3 `font_button` (minor_heading, text), 4 `font_heading` («Fine», aggiunta solo se +0x68); dissolvenza in entrata
  sotto y=126 e in uscita da y=390 (0x186) fino a 515. Testi da `Italian/ps2/Credits.xml`. Ricostruzione: `tools/credits.py SCORRIMENTO [--end]`.
  [Ipotesi] l'altezza di ogni riga è il `lineheight` del carattere (34); l'altezza reale è il campo +6 della grafica di carattere.
- Introduzione illustrata: il testo è colorato con `font_system` (220,200,180); `tools/cutscene.py` ora applica il filtro e la cattura coincide. [Verificato]

## Animazione di costruzione della Cittadella (2026-12-12)

- `img_citybuildeffect` (`0x00105748` → `0x00107230`, dati = menu città `0x002F8BD8`): [Letto]. L'avvio è `0x00107118(menu, edificio)`: +0x78 = 1,
  +0x7c = indice edificio, +0x80 curva di scala e +0x84 curva «255 → 80 → 0», entrambe `cBezierController1D` (`0x00209aa8` costruttore,
  `0x00209ad0` valutazione: curva quadratica di Bézier fra tre valori) lunghe 0,8 s dal tempo `DAT_00318e48`/1000. La scala va 1 → 2 (controllo) → 2,5.
- Ad ogni fotogramma ridisegna le grafiche `icon_bld*` dell'edificio (tabella `0x002C01C0`, 0x20 byte per edificio: +4 quante, +8 i nomi;
  p.es. edificio 6 = `icon_bld7a`, `icon_bld7b`) ingrandite attorno al centro del proprio widget. `icon_effect` precede le `icon_bld*`
  nel layout `CityMenu.xml`, quindi l'ingrandimento resta sotto gli edifici e se ne vede l'alone.
- Ricostruzione in `tools/menu_screen.py` (`city_build_effect`, `bezier`, `find_window`), provata su `citadel.bin` con curve finte scritte nella copia della RAM.
  [Verificato dal codice] scala e posizione; [Ipotesi] fusione additiva e uso della curva 255→0 come trasparenza (la funzione la calcola e non la usa);
  [Da chiarire] il confronto con una costruzione vera (non riproducibile con la Cittadella completa dell'eroe di prova).
- Prova dal vivo (2026-12-12): azzerando il byte «costruito» dell'edificio 0 (eroe +0x190+indice, funzione `0x00192ec0`) la Cittadella mostra l'edificio come sagoma blu con barra «Segreta 250» e ✕ lo costruisce (oro −250, avvio di `0x00107118` da `0x00105dc4`). [Verificato] il byte `+0x78` del menu `0x002F8BD8` resta a 1 per circa 0,85 s (campionato 0,14 → 0,99 s), coerente con le curve da 0,8 s. [Da chiarire] i fotogrammi dell'effetto non sono stati catturati (la pausa arrivava a effetto finito e la finestra di PCSX2 produceva catture ingrandite): il confronto visivo resta da fare.

### Esito del confronto dal vivo dell'animazione di costruzione (2026-12-12, conclusione corretta il 2026-12-18)

- Procedura: azzerare il byte «costruito» (eroe `0xe92960`+0x190+indice), uscire dalla Cittadella e rientrare (la schermata legge lo stato solo all'apertura), premere ✕; campionare `0x002F8BD8+0x78` e mettere in pausa a ~0,2 s dall'avvio (`bf0..bf2`, cattura a gioco fermo).
- [Verificato] nel gioco **non c'è alcun alone ingrandito**: l'edificio passa dalla sagoma blu semitrasparente all'edificio pieno con una dissolvenza (tre fotogrammi, ~0,2 s l'uno). La mia ricostruzione additiva (copie ingrandite fino a 2,5× con luminosità additiva) aggiungeva un alone che nel gioco non esiste: **ipotesi smentita e ritirata** (`city_build_effect` rimossa da `menu_screen.py`; `img_citybuildeffect` torna fra le grafiche non disegnate).
- [Letto] le curve di scala (1 → 2 → 2,5) e di valore (255 → 80 → 0) di `0x00107118` e la durata di 0,8 s restano corrette come dati; [Da chiarire] cosa mostri esattamente la blit scalata di `0x00107230` (nel gioco invisibile: probabile colore con alpha nullo) e quale parte del codice faccia la dissolvenza sagoma → edificio (non `0x00107230`).

## Risultato dei minigiochi (2026-12-12)

- «Studia incantesimo», vittoria (`res2`): il popup «Vittoria! Hai appreso un nuovo incantesimo.» con «Okay» sopra la schermata con gli obiettivi tutti spuntati (0 / 0) coincide con il disegnatore generico, senza codice nuovo [Verificato]. Dopo «Okay» si torna alla Cittadella.
- Come ottenerlo: gli obiettivi del minigioco (50, 67, 33, 16, 3 per le quattro gemme e le pergamene) stanno in RAM a `0x002F9EF4` (5 parole); azzerandoli, la prima mossa dà la vittoria.
- «Crea un oggetto»: nella griglia l'incudine/martello ha tipo `0x11` (17) ([Verificato] dalla griglia di `play_battle.py`). La vittoria si ottiene distruggendo quei pezzi; non l'ho raggiunta. [Da chiarire] schermate di vittoria e di sconfitta della forgia e sconfitta di «Studia incantesimo» (nessuna mossa disponibile): non catturate.
- Forgia, prove dal vivo (2026-12-12): l'incudine/martello (tipo 17) cade con la griglia e **viene distrutta quando una combinazione avviene sulla riga più bassa accanto a lei**; allora si accende un'icona in «PUNTI» (1 di 4 provata). [Verificato] dal comportamento (scrivendo tre gemme uguali nella riga bassa vicino all'incudine e facendo una mossa). [Da chiarire] l'indirizzo del punteggio in RAM: dal confronto di due copie (0 → 1) restano 96 candidati e il test su `0x002F9418` non ha avuto effetto; nessuna vittoria della forgia catturata.
- Forgia, vittoria (`fv1`, 2026-12-12): [Verificato] il popup «Vittoria! Hai creato un nuovo oggetto.» con «Okay» coincide con il disegnatore generico; dopo «Okay» si torna alla Cittadella (`fv2`). Si ottiene allineando tre incudini (tipo 17) in riga: scrivendo `17` in tre celle della riga bassa (`base + colonna*72 + 8*8`, `base` = `gp_global(0x1A87D0)`) e facendo una mossa. Il punteggio in RAM resta sconosciuto, ma non serve. Le schermate di sconfitta dei minigiochi restano [Da chiarire].
- Sconfitta dei minigiochi (`df1` «Studia incantesimo», `ef1` «Crea un oggetto», 2026-12-12): [Verificato] il popup «Sconfitta!» («Non hai appreso questo nuovo incantesimo.» / «Non hai creato questo nuovo oggetto.») con «OK» (△) e «Riprova» (✕) coincide con il disegnatore generico. Si ottiene scrivendo nella griglia un tabellone senza mosse possibili (tipo = `(riga + colonna) % 7 + 1`, per le 64 celle: `base + colonna*72 + (riga+1)*8`) e tentando uno scambio: il gioco rileva «nessuna mossa» e mostra la sconfitta. «OK» riporta alla Cittadella.

## Multigiocatore locale con due pad (2026-12-12)

- Pad 2 virtuale: in `PCSX2.ini` `[Pad2] Type = DualShock2` (senza tasti assegnati; copia di sicurezza `PCSX2.ini.bak-pre-pad2`); `pcsx2_play.py p2:cross` scrive il pulsante nel buffer della porta 1 (`0x00360760 + 0x14`) e il gioco lo vede [Verificato]: il riquadro «Giocatore 2 – Premi ✕» si completa col secondo eroe.
- `img_large_hero2` è lo stesso callback di `img_large_hero` (`0x001a20d0`) con dato 1 = giocatore 2 ([Verificato] da `Assets.xml`); l'eroe viene cercato con la chiave `*(0x002fa648 + 4·giocatore)` (`0x001a1920`). `map_draw.current_hero(server, player)` e `menu_screen.hero_sheet/hero_header` ora accettano il giocatore. «Multigiocatore locale» con due eroi (`mp2`) coincide con la cattura [Verificato].
- «Multiplayer» richiede almeno due eroi sulla card: con uno solo mostra «Crea un eroe in modalità giocatore singolo prima di accedere al multiplayer.» [Verificato] (con l'eroe di prova da solo l'avviso compare; dopo aver creato Forthas la schermata si apre). Il testo dell'avviso non lo dice: indicazione dell'utente, confermata dalla prova.
- Battaglia multiplayer a due (`mpb1`, 2026-12-12): [Verificato] il disegnatore di battaglia (`compare_screen.py --battle`) riproduce la schermata con i due eroi (Forthas a sinistra, l'eroe di prova a destra), le liste degli incantesimi, «Battaglia multiplayer» e «Turno: 1», senza codice nuovo. Il pad 1 l'ha premuto l'utente, il pad 2 il pulsante virtuale (`p2:cross`).
- Fine battaglia multiplayer (`mpr1`, 2026-12-12): [Verificato] «Vince il giocatore 2», «Nuovo record», guadagni, bonus del vincitore e «Record/Continua» coincidono con la ricostruzione (stesso popup della vittoria singola, nessun codice nuovo). Ottenuta con vita 1 a Forthas e mosse del pad 2 (`play_battle.PORT = 1`). `img_tmsg`/`img_help_gm` restano non disegnate (vuote qui).
- Titoli di coda, prova di chiamata diretta (2026-12-12): `QUEST_ROLL_CREDITS` (`0x001ccd08`) è chiamata da `Q3Q7.lua` (`OnEnd`, ultima missione) e chiama `0x0010cd08(0)`. `tools/inject_credits.py` dirotta il PC su `0x0010cd08` dal breakpoint di lettura del pad (0x001ea104) e ripristina i registri. [Verificato] la funzione ritorna e crea il menu (`0x002f8fc8` = 1), ma dalla mappa non compare nessuna schermata (8 catture a 0,3 s) e dal menu principale il gioco è tornato al titolo. [Da chiarire] cosa manchi (altro stato del flusso della missione, o `FUN_00213950` accoda soltanto): i titoli non sono stati ottenuti.
- Titoli di coda, analisi in Ghidra (2026-12-12): [Letto] `0x0010cd08` costruisce il menu con `0x00213780` (carica il layout `CreditsMenu` con `0x00214210`; solo se ritorna 0 imposta `+8` e `+9` a 1) e lo mostra con `0x00213950`, che esce subito se `+9` è 0. Nella prova dal vivo `+8`/`+9` restavano 0: [Ipotesi] il caricamento del layout è fallito o non completato nel contesto dove l'ho chiamato (il breakpoint del pad). Altro chiamante: `cOptionsMenu::vf11` (`0x0013c410`) con evento `0x96` (150): [Verificato] `ps2/OptionsMenu.xml` ha solo i pulsanti con id 0, 1 e 17, quindi nessun pulsante lo invia; resta raggiungibile solo da `QUEST_ROLL_CREDITS`.
- Titoli di coda, verifica dal vivo (2026-12-12, `cr2`): [Verificato] chiamando `0x0010cd08(0)` con un trampolino in RAM (`tools/inject_credits.py`) i titoli compaiono e coincidono con `tools/credits.py` (testi, tipi di carattere, dissolvenza in entrata, interlinea 34 e scorrimento letto a +0x54; scarto verticale di 3-4 px, lo stesso del resto delle catture). Correzione: le prove precedenti fallivano perché il gioco era rimasto fermo sul breakpoint del pad e `write_register` su `pc` non sposta l'esecuzione; il trampolino sostituisce la `jal 0x00239e90` (0x001ea0fc) con una `jal` a 0x01E00000 e la rimette a posto alla prima esecuzione. `credits.draw` è ora il callback `img_credits` di `menu_screen`. La nota «analisi in Ghidra» qui sopra (caricamento fallito) è superata: il layout si carica.

## Frecce del viaggio sulla mappa (2026-12-12)

- [Letto] fine di `0x001376e0`: con il byte `+0xb0` della vista `0x002f9620` acceso, per ogni angolo (float) del vettore `+0xb4..+0xb8`
  si disegna con `0x00223ea8` (rotazione −angolo) il ritaglio (480,0,32,32) di `bmp_skin_battlemisc`, ridotto a 24×24, centrato sul nodo
  dell'eroe, a distanza r = contatore/2 + 40 (contatore a `0x002f5614`, +2 a ogni disegno, da 0 a 66, quindi r pulsa fra 40 e 73):
  x = r·sin(angolo), y = −r·cos(angolo) (angolo = direzione dal nord in senso orario; correzione del 2026-12-12: la prima versione aveva seno e coseno scambiati, errore non visibile con angoli a multipli di 90° scelti a mano).
- [Verificato] con cinque angoli scritti a mano in RAM (0, ±π/2, π, π/4: le posizioni coincidevano come insieme) a Bartonia: posizioni, dimensione
  e rotazione coincidono con la cattura `ar1` (`menu_screen.travel_arrows`); opacità ~0,55 a occhio ([Ipotesi]: il gioco usa il colore corrente
  impostato prima, non letto). Il centro è la città dove si trova l'eroe (`+0x1b8`), non la figura dell'eroe (che ha il punto d'ancoraggio 32 px più in basso).
- [Verificato] chi le accende: `cMapMenu::vf11` (`0x001337f0`), evento `0x1f` = **R1** (`gp_quests` in `MapMenu.xml`): da stato 1 a stato 2
  (`+0xa0`), `+0xb0` = 1 e `0x00137b60(menu, +0xa4)` riempie il vettore; un secondo R1 torna a stato 1 e spegne le frecce; gli eventi `0x14..0x1b` (pulsanti missione)
  scelgono la missione e svuotano il vettore. `0x00137b60` prende la missione `+0xa4` dell'eroe (`+0x1c0 + 8·i`), ne ricava i nodi di destinazione (`0x00173cf8`) e per ognuno
  più lontano di 40 punti (massimo fra |dx| e |dy|) dal nodo dell'eroe aggiunge l'angolo della direzione. Quindi **le frecce indicano dove andare per la missione scelta**.
- [Verificato] con l'eroe di prova e la missione «Carne di Serpente» (cattura `y1`): un angolo (−2,916 rad), freccia sotto Bartonia, posizione e rotazione coincidono dopo la correzione.
- Osservato di passaggio: indicando un nodo col cursore la casella in alto a destra mostra una scheda del nodo (immagine, nome, descrizione, es. «Siria») al posto dell'elenco missioni (vista `+0x60`): ancora da ricostruire.

## Scritte volanti sulla mappa (`img_tmsg_map`, 2026-12-12)

- [Letto] `0x001375f0`: lista della vista della mappa `0x002f9620` a `+0x64..+0x68`, voci da `0x34` byte con lo stesso schema dei messaggi di battaglia
  (`+4` testo, `+8` colore → carattere `font_msg_*` con `0x00136c60`, `+0x1c/+0x20` posizione, `+0x2c` trasparenza); creata da `0x00136d78` (chiamata da `0x0016bc20` e `0x0018de18`), che sposta
  il testo per tenerlo a 8 punti dai bordi; disegnata con `0x002296e8` (x = centro). Ricostruzione: `menu_screen.map_messages`.
- [Verificato] con una voce scritta a mano in RAM (testo «Prova +125», colore verde, tempi validi): font, colore e posizione coincidono con la cattura `tm3`. Una voce con scadenza 0 viene tolta subito dal gioco.
- [Da chiarire] quali eventi della mappa creino davvero messaggi (candidati: i chiamanti `0x0016bc20`, `0x0018de18`), movimento e dissolvenza non osservati dal vivo (stesse regole dei messaggi di battaglia: [Ipotesi]).

## Scheda del nodo indicato sulla mappa (2026-12-12)

- [Letto] fine di `0x001366b0` (`img_questpic`): con la vista `+0x60` non nulla (nodo indicato dal cursore) e stato `+0xa0` diverso da 2, invece della data e delle missioni
  si disegna il ritaglio (indice%6·85, indice/6·106, 85×106) di `bmp_cities` (`Cities.jpg`) in (x−8, y−8) con `0x00223cc8`. Nome e descrizione sono già resi dal layout.
  Indice: dal primo campo dell'oggetto indicato (tipo 1, 2 o 3): tipo 1 `*0x002f5998 + n·0x480 + 0x450` (n a `+0x74`), tipo 2 `*0x002f5c60 + n·0x458 + 0x444` (n a `+0x74`),
  tipo 3 `*0x002f5d98 + n·0x458 + 0x450` (n a `+0x78`). Ricostruzione: `map_draw.node_picture`.
- [Verificato] per «Nido delle Viverne» (tipo 2) ed «Enmouth» (città): immagine e posizione coincidono con le catture `nd1` e `nd3`. Le dimensioni disegnate (≈102×130, non 85×106)
  sono state misurate sulla cattura: [Ipotesi] il rapporto 1,2 viene dal modo in cui `0x001f6ba0` usa l'ultimo argomento (100); non letto. Tipo 3 non provato.
- Correzione collegata: le strade del percorso indicato (stato 1 e 2, spessore 4,5) apparivano troppo spesse; nel gioco sono ≈2 punti: [Ipotesi misurata] spessore = valore/2, minimo 1,6.

## `img_tmsg` fuori dalla battaglia e `img_help_gm` (2026-12-12)

- [Letto] `img_tmsg` (`0x0010f250`) sceglie la lista in base a flag: `GameMenu+0xa` (`0x002f90a2`) acceso → battaglia (`0x00116fc0`, già ricostruita);
  altrimenti `0x002f9eb2` acceso → Bottega (`0x00155dc8`, lista a `0x002f9cf0+0x7c..0x80`), altrimenti `0x002f93da` acceso → pagine dell'eroe
  (`0x0012f150`, lista a `0x002f9318+0x58..0x5c`). Stesse voci da 0x34 byte: tipo 0 = testo (`+4`, colore `+8` → `font_msg_*`, posizione `+0x1c/+0x20`, trasparenza `+0x2c`),
  altri tipi = fasce di `Messages.png` (1 → y 0, 2 → 100, 3 → 200, 6 → 400, 0xb (Bottega) o 0xc (eroe) → 300, 512×100). Spiega perché `img_tmsg` risultava vuota in tutte le
  schermate catturate: serve un messaggio attivo nella lista di quella schermata (non provocato; [Da chiarire] quali azioni lo creino). `img_pmsg` ha la stessa logica (`0x00157258`, solo Bottega).
- [Verificato] `img_help_gm` (`0x0010f170` → `0x00119858`, dati `GameMenu` `0x002f9098`) è l'aiuto in battaglia. Si vede col pad: **L1** porta il fuoco sull'elenco degli incantesimi
  (`+0xa0` = 10 per il primo; giù → 11, ...) e **cerchio** accende `+0x114` (col pad) e mostra il riquadro con titolo e descrizione dell'incantesimo («Diritto divino»);
  un altro tasto lo spegne. `menu_screen.game_help` lo disegna (cattura `hg2`): coincide, titolo `font_system_dark` centrato, righe `font_small` centrate ogni 26 punti.
  Gli altri stati sono stati ricostruiti il 2026-12-14 (sotto). Non ricostruito il ramo con `+0x24` di `FUN_0021b470` uguale a 1 (righe a sinistra).

## Fuoco sui pannelli della battaglia e relativi aiuti (2026-12-14)

- [Letto] Stato `+0x10c` di `GameMenu` (`0x00112970`, `0x00112220`): 2/3 incantesimi, 4/5 oggetti, 7/8 resistenze,
  9/10 effetti attivi, 11/12 abilità (coppie eroe/avversario); indice della voce a `+0x110`, indice dell'aiuto a
  `+0xa0` (0/1 abilità, 2..9 resistenze, 10.. e 20.. incantesimi, 0x1e..0x25 oggetti, 100.. effetti).
- [Verificato in gioco] Ogni voce col fuoco ha il bagliore degli incantesimi (`Skin_Battle_Misc` 0,206,200,50), anche
  con «Altre info» chiuso. [Letto] `0x001a2a28` legge `+0x10c` e `+0x110`: ritratto 120x120 (abilità), effetto 30x30,
  oggetto 80x80 (16 punti oltre l'icona), resistenza 82x72.
- [Letto] Percorso (`0x0011b0d0`, `0x0011b188`, `0x0011b228`, `0x0011b308`, `0x0011b370`, `0x0011b3b8`): su dal primo
  incantesimo alle resistenze (la seconda); da lì su agli oggetti (2x2), poi agli effetti (se ce ne sono) e alle
  abilità; giù al contrario. Sinistra e destra scorrono resistenze, oggetti ed effetti a giro. L1/R1 senza
  incantesimi portano sugli oggetti.
- [Letto] Testi e posizioni (`0x00117938`, `0x00119858`, punti da `pad_gamechar0/1`, x 50 e 835):
  `[HELP_RESISTANCE%d]`, `...a]` (col valore, al più 100), `...b]`; oggetto: nome e descrizione; effetto: nome,
  `[STATUS_DURATION1..3]` in rosso, descrizione; abilità: riquadro 305x192, icone `bmp_charicons`, valori rossi se
  ridotti e blu se aumentati rispetto alla base (`+0x34`).
- Differenza voluta dall'utente: le caselle oggetto vuote si saltano (nell'originale prendono il fuoco senza riquadro).
- Ricostruito in `cGameMenu` (`Mode::Info`) e `Battle::DrawInfoBox`; [Verificato] solo nel porting, con foto dei
  quattro riquadri (`--keys`, incontro con `MKNI`). Bagliore e percorso confrontati con PCSX2 (battaglia con un Orco).

### `img_tmsg` nei minigiochi: verificato (2026-12-12)

- [Verificato] Nella forgia («Crea oggetti», flag `0x002f93da`, menu `0x002f93d0`, lista a `+0x58`) la fascia «5 di un tipo» è disegnata da `0x0012f150` con `Messages_Item.png`
  (non `Messages.png`: sottotitolo «Distrugge tutte le gemme uguali»; righe a y 0, 100, 200, 300, 400 = Game Over, 4, 5 di un tipo, Incudine e Martello, Sforzo eroico). Cattura `fb1`, coincide.
  `menu_screen` registra `img_tmsg` → `battle.minigame_messages`. [Correzione] sopra avevo associato `0x002f9eb2` alla Bottega e `0x002f93da` alle pagine dell'eroe: i flag sono
  del gioco degli incantesimi (`0x002f9eb2`, lista `0x002f9ea8+0x7c`, [Ipotesi] `Messages_Spell.png`) e della forgia (`0x002f93da`); gli stessi flag di `board.md`.
- Non verificate: le fasce dello studio degli incantesimi (tipo 0xb) e i tipi 0xc/0xb sulle righe dell'immagine.

## Mappa: movimento, cursore e segnali (2026-12-13, `port/MapView`)

Tutto [Letto] dall'eseguibile e dai dati salvo dove detto; il confronto visivo è con la cattura `y1`.

- **Cursore** (`cMapMenu::vf02`, `0x00134050`): grafica `img_gpcursor` (8 fotogrammi di 125 ms, 64×64). Croce = 6 unità,
  leva per gradini (oltre 250, 350, 450, 550, 650, 800 millesimi: 1, 2, 3, 5, 6, 7); 50 punti al secondo per unità.
  Resta a x 60..964, y 50..708 sullo schermo e ai margini trascina la mappa (limiti dell'angolo: x 103..1022, y
  −116..1278, `0x00133550`). Senza spinta va sull'elemento più vicino fra quelli a schermo (`0x00171628`), 12 punti a
  fotogramma. La mappa **non** si ricentra sul luogo indicato.
- **Eroe** (`0x001da518`): figura dall'attributo `sprite` del ritratto scelto (`Assets/Professions`); con una
  cavalcatura, prima la figura del mostro (`<Sprite id>`) in `walk`, poi l'eroe in `ride`. Fermo è rivolto a sud.
  Cammino (`0x0016c4c8`): 120 punti al secondo, angolo orario da nord lungo la tratta.
- **Incontri** (`0x001da2b0`): il mostro in `wait` (pulsa) a metà della strada.
- **Città** (`0x001d9550`, `0x001d9c50`): stato 1 livello troppo alto, 2 libera, 3 presa (bandiera, 4 fotogrammi di
  150 ms), 4 in rivolta (due `SmallSmoke` e due `SmallFire`). Castello grande se il byte 6 del luogo è 1 (cittadella).
- **Segnali di missione**: rosso principale, verde secondaria, verde piccolo già riuscita, grigio livello troppo alto,
  «i» blu voce; precedenza in quest'ordine (voce solo se non c'è altro); nessuno se il byte 6 è 3. Oscillano di 20
  punti, uno ogni 25 ms.
- **Nodi** (`0x001db890`): bandierina a 4 fotogrammi di 140 ms. **Rovine** (`0x001db108`): `SmallSmoke` se concluse,
  `RuinSparkle0` se meta di una missione; le città meta di missione hanno `RuinSparkle1`.
- **Strade**: nere (ARGB `96000000`, spessore 1); 4,5 e nere o rosse negli stati 1 e 2. [Ipotesi] stato 1 = percorso
  indicato, 2 = viaggio in corso; spessori a schermo presi dalla misura precedente.

- **Figurina della scheda**: l'attributo `icon` di città, rovine e nodi, cella di `Cities.jpg`.
- **Nemici sulla mappa**: solo quelli nell'elenco salvato dell'eroe ([Verificato in memoria], gestore della mappa
  `+0x60`); ne compare o sparisce al più uno dopo ogni tratta (`0x00163188`, `Journey::RollEncounters`).

[Ipotesi] / non fatto: in viaggio la telecamera segue l'eroe (l'originale lascia muovere il cursore); le frecce del viaggio (R1) non sono nel porting.

## Confronto schermata per schermata con due catture a 0,75 s (2026-12-13)
Metodo: stesso salvataggio nel gioco (PCSX2, `pcsx2_play.py`) e nel porting (`--keys`, `--shot`).

- [Verificato] Menu di pausa (scelta iniziale su «Esci dal gioco»), conferma d'uscita (`gp_yes`/`gp_no`), menu
  principale, «Giocatore singolo», mappa (data estesa `0x00187968`, calici delle missioni, menu del luogo `0x00101fc8`).
- [Verificato] Inventario dell'eroe, nove linguette: colonne per linguetta, contrassegni, valore delle ricompense
  (`Awards/*.lua`, `QUEST_ADD_SKILL`), barra sempre presente.
- [Verificato] «Ottieni missioni»: icona (`Data icon`), colore della riga, scheda aperta da sola con una missione.
- [Verificato] Bottega: intestazioni senza pulsante; schede «Altre info» (`0x0014f208`) sopra la riga scelta
  (y = riga − (172 + 30 × righe), minimo 60), in vendita con i prezzi a un quarto.
- [Verificato] Oggetti forgiati (`J` base modifica potenza): nome `[RUNE_potenza_HELP]` con `[RUNE_base_modifica_NAME]`,
  descrizione di base e potenza col numero calcolato, icona di `<BaseModifier>`, posto della base, costo 4.
- [Verificato] Cittadella: in alto descrizione del pulsante scelto e oro; al ritorno la scelta è «Crea oggetti».
- [Verificato] Tempio: i pulsanti non sono collegati nel file (si scorre per abilità); riquadro dell'abilità
  (`0x00101320`) con gli effetti al grado attuale e al successivo, dalle curve di `BoardRewards.hpp`
  (mana massimo `(g+1)/2`, turno extra `ChanceCurve × 0,25`, jolly `× 0,125`, Morale: vita `g×3/2`, resistenza `g/20`).
- [Verificato] Studio degli incantesimi: una riga per prigioniero e incantesimo, seconda colonna a 340; difficoltà
  da `score − 5 × (masks + keys)` (`0x001482c0`). Cavalcature: seconda colonna a 200.
- [Verificato] Forgia: intestazioni dei tre tipi, nessuna runa preselezionata, «Scegli Runa» col quadrato, scelte in
  rosso, «Okay» solo con tre rune. Sette righe visibili.
- [Verificato] Riquadri di aiuto: larghi quanto la riga più lunga più 12; incantesimi = `DESC` e `DETL`, cavalcature =
  `[MONSTER_x_CAPT]`, rune = `[RUNE_x_DESC]`.
- [Ipotesi] Il passaggio di livello usa lo stesso riquadro e lo stesso scorrimento del Tempio (non catturato).
- [Verificato] Camera sulla mappa all'apertura (`0x00133630`): vedi `port_differences.md`.
- [Da chiarire] `img_citybuildeffect` non disegnato.
- [Verificato] Tendine aperte (`0x00227868`): pezzi di `<Drop>` (`topheight`), voci a passi di 34, `font_hi` su quella
  indicata. Tendina da pad: icona del pulsante e testo spostato. Campo del nome: icona, testo spostato di
  `2 × buttonx + buttonwidth`, cursore `img_editor_blink` sotto la lettera.
- [Letto] Scrittura del nome col pad (`0x00228ac8`, lettere a `0x002ea9e8`): su/giù cambiano la lettera, R1 avanza,
  L1 cancella, cerchio apre. [Ipotesi] croce conferma e triangolo annulla (non provati nel gioco).
- [Verificato] Record: intestazioni con nomi ripetuti, tradotte una per una.
- Punteggi (`0x00159ca0`, `0x001598c0`, `0x0015b3e8`): [Letto] il punteggio si calcola a ogni battaglia vinta o persa;
  va in classifica solo nei tipi di partita 0 (giocatore singolo) e 4 (sfida a due), per il primo giocatore e sempre
  nella tabella del giocatore singolo; data `mm-gg-aa`. Il porting fa lo stesso (`Battle::ScoreEntry`).
  [Da chiarire] il contatore `+0x30` dei turni (vale 250 punti per unità) resta 0: nessuno scrittore trovato.
- [Verificato] Sfida a due: «Inizia battaglia» sotto i due riquadri, «Liv. Succ.» solo con punti da spendere
  ([Ipotesi]); nell'originale il secondo entra premendo croce sul suo pad, nel porting è già dentro (un solo pad).
- [Verificato] Battaglia: il pannello mostra oro ed esperienza totali dell'eroe. Uscire dalla battaglia la conta fra
  quelle combattute e il menu torna sul pulsante da cui si era partiti.
- [Letto] Aiuto dell'incantesimo (`0x00119858`, `0x0011f2c8`): `DESC` e `DETL` a capo a due terzi della più lunga
  (minimo 200, massimo mezzo schermo), riquadro largo quanto la riga più lunga più 10. [Verificato] su tre incantesimi.
- [Verificato] (2026-12-13) Il Negromante non parte con oro: quello visto è raccolto con la prima mossa (muove per primo).

### Ancora da confrontare
Nessuna voce dell'elenco precedente: chiuse il 2026-12-13 (sezioni qui sotto). Taverna (`tav1`/`tav2`) e dialoghi erano
già stati confrontati. [Da chiarire] filmati `.pss`, banner con più compagni insieme, stemma negli altri tipi di scontro.

## Comparsa e scomparsa dei nemici e delle rovine (2026-12-13)
- [Letto] `0x00172d38` (incontri) e `0x001722c8` (rovine): particelle sul punto della mappa con `0x00135e80(0x002f9620, nome, x, y)`
  e un suono: `NewEncounter` + `snd_addencounter`, `RemoveEncounter` + `snd_removeencounter`, `NewRuin` + `snd_addruin`.
- [Verificato] Chiamata diretta di `NewEncounter` su Bartonia (`tools/inject_call.py`): bagliore arancione di circa un secondo,
  uguale nel porting (`--keys ...,spawn:CODICE`).
- Porting (`MapView::Announce`): confronta l'elenco dell'eroe con quello del fotogramma precedente, qualunque
  chiamata lo abbia cambiato.

## L1 e R1 sulla mappa (2026-12-13)
- [Verificato] L1 (`gp_inv`, id 30) apre l'inventario. R1 (id 31) passa alla modalità missioni (`cMapMenu +0xa0` = 2): cursore
  fermo, riga della missione evidenziata, freccia verso la meta; croce apre la scheda della missione, chiusa la quale
  la mappa è di nuovo normale. Porting: `Campaign::ShowArrows`, `MapView::DrawArrows`.
- [Ipotesi] su e giù cambiano missione e triangolo esce (nel gioco provato con una sola missione).

## Menu del luogo e incontro (2026-12-13)
- [Letto] `0x00173858`: il menu del luogo è largo 256, più 64 finché la voce più lunga non ci sta con 48 di margine
  (con «La tua Cittadella» 320). [Verificato] sui pezzi in memoria e a schermo.
- [Verificato] Incontro su strada: le figure grandi del mostro (`img_mimpics`) mancavano nel porting.

## Stemma prima dello scontro (2026-12-13)
- [Letto] `0x001ae330/370/6xx/720` avviano `0x001afb48` e suonano `snd_battle`; disegno `0x001aef90`, fasi `0x001af740`
  (400, 400, 400, 500, 700 ms), ritagli di `CombatEffectBits` (scudo, due asce, teschio) attorno alla figura dell'eroe.
- [Verificato] Incontro su strada, poi la scheda del nemico. Porting: `Campaign::Intro`, anche per il guardiano delle
  rune ([Ipotesi]). [Da chiarire] quali altri scontri lo usino.

## Banner dei compagni nel porting (2026-12-13)
- Mancava del tutto (`ACTIVATE_COMPANION` era ignorata). Ora `Battle::DrawCompanions`, col suono
  `snd_activatecompanion`. [Letto] `0x00107c00`: posti (100, 200), (400, 400), (300, 150), (50, 400).
  [Da chiarire] altezza esatta delle fasce scure.

## Vittoria e passaggio di livello (2026-12-13)
- [Verificato] Vittoria in un incontro sulla mappa e scheda dei punti abilità, con l'esperienza scritta in memoria a un
  passo dal livello: la scheda coincide. Unica differenza: il gioco non offre «Record».
- [Letto] `0x0015b6d8`: `gp_hiscore` è nascosto per i tipi di partita 1, 2, 6, 7, 8. Corretto nel porting.
- [Verificato] Scheda Compagni dell'inventario: coincide senza modifiche.

## Premi, scie, cursori e pulsanti nel porting (2026-12-13)
- [Letto] Pulsanti: `Assets.xml` definisce `<Animation>` (`img_buttsmall_hi`, `img_buttwide_hi`, ...:
  8 fotogrammi da 100 ms, 0 1 2 3 1 0 3 2). Nel porting seguono un orologio comune ([Ipotesi]).
- [Letto] `0x00115440`: la scia non è un emettitore che si sposta: a ogni aggiornamento nasce una particella
  `Message<Colore>` nel punto raggiunto (500 ms in tutto); ogni emettitore ha una sola particella. Fotogramma di 20 ms
  [Ipotesi].
- [Letto] `0x001152d0`, arrivi dall'angolo di `icon_gamechar0/1` (50 e 724, 50): barre verde/rossa/gialla/ciano a
  +142/172/202/232, y +106; oro (arancione) y +94 ed esperienza (viola) y +120, x +268 (lato 0) o -18 (lato 1); teschi
  al ritratto avversario (+61, +80). Nomi dei tipi 4 e 5: `MessagePurple`, `MessageOrange` (`0x00114808`).
- [Letto] `0x001ac2d8`: il «+N» di una linea parte dalla media dei centri delle celle, 20 punti sopra; un testo per voce
  nell'ordine terra, fuoco, aria, acqua, oro, stelle, teschi (bianco, il danno), ognuno 32 punti più in alto.
- [Letto] `0x001a8dd8`: a uno scambio **valido** parte `SwapGem` (giocatore) o `SwapGemAI` (mostro) sulle due celle; corregge
  la nota precedente che li dava per soli suoni. Lo scambio non valido dà solo movimento, saetta e messaggi.
- [Letto] `0x001aa1d8`: per uno scambio del mostro `MoveGemAI_0/1` sulle due celle, poi 1000 ms di attesa.
- Non ricostruito: la freccia di direzione, il ritardo della scelta di un incantesimo del mostro (`0x001aa3c8`).

## L1/R1 in battaglia, cerchio sulla mappa, disegno delle rovine (2026-12-13)
- [Letto] `0x00112970`: con una lista di incantesimi aperta Annulla, L1 e R1 tornano al tabellone (anche il tasto della
  lista opposta); con una gemma scelta anche L1 e R1 la annullano.
- [Verificato in gioco dall'utente] il cerchio chiude il menu del luogo sulla mappa.
- [Letto] `0x001db378`: il ritaglio di una rovina in `Sites.png` viene dal campo `+0x78`: x = `(t % 4) * 128` (+64 se
  conclusa), y = `(t / 4) * 64 + 228`. [Verificato] su «Pietra dei Warg» che `t` è `Data type` del file della rovina,
  non `Graphics icon` (che sceglie la figurina della scheda in `Cities.jpg`).

## Segnalino, fondi delle prove, ritorno alla Cittadella, ripetizione (2026-12-13)
- [Verificato in memoria] la figura dell'eroe (`*0x002f5ab0` +4, +6) sta 32 punti sotto il luogo: Vespaio `CDKO`
  (1712, 737) -> (1712, 769). [Ipotesi] stesso scarto ovunque.
- [Letto] `0x001ea280`: croce e leva (oltre un quarto della corsa) si ripetono ogni 300 ms finché tenute.
- [Letto] `0x00146830` (`cSelectRuneMenu`): premere una riga (id 10..17) sceglie la runa; quadrato (id 2) richiama lo
  stesso codice sulla riga indicata. [Verificato in gioco dall'utente] col pad croce non sceglie le righe:
  solo quadrato (gli id 10..17 non sono raggiunti da croce).
- [Verificato in gioco] la forgia usa un fondo proprio (`Skin_Backdrop_Minigame`), col ritratto e il nome dell'eroe,
  nome e poteri dell'oggetto, regole `Rules_ItemGame` e all'apertura il riquadro dell'obiettivo (misure di
  `SmallMessageMenu`). [Ipotesi] lo studio allo stesso modo; la cattura con `Skin_Backdrop_Capture` (due ritratti).
- [Verificato in gioco dall'utente] uscendo da forgia, studio e
  addestramento si torna al menu della Cittadella.

## Battaglia e minigiochi confrontati con l'emulatore (2026-12-13)
- [Verificato in gioco] minigiochi: cursore ad anello come in battaglia (cambia colore con la gemma scelta), parte dalla
  quinta colonna (anche in battaglia), scambi e cadute animati, scintille del colore abbinato.
- [Verificato in gioco] studio: «+N» sulle gemme e scia verso l'obiettivo, conteggi «n / m», descrizione più dettaglio,
  riquadro iniziale senza titolo.
- [Verificato in gioco] START apre il menu di pausa; «Esci dalla battaglia» da forgia e studio porta alla Cittadella senza
  avvisi, da un addestramento alla mappa.
- [Verificato in gioco] l'addestramento chiede conferma (No/Sì) con livello dell'avversario e secondi per turno.
- [Verificato in gioco] nella Cittadella su e giù scorrono Crea, Studia, Addestra, Migliora; destra non muove.
- [Da chiarire] cattura (non osservata), suoni dei minigiochi, mossa non valida (implementata da `0x001a8dd8`, non
  osservata).

## Fine delle prove e annunci (2026-12-13)
- [Letto] `0x00146830`: se l'oggetto c'è già, domanda `[RUNEDUP_HEADING]`/`[RUNEDUP_TEXT]`; con «Sì» parte la stessa forgia.
- [Letto] `0x0012c9c0`, `0x0012ce58`, `0x0012cfc0`, `0x00152e68`, `0x00153398`, `0x00153520`, `0x00102a68`: vittoria con
  «Vittoria!» e il suo messaggio; sconfitta con «Sconfitta!», «Riprova» o `[DONE]`. [Ipotesi] messaggio della cattura
  riuscita: il nome della creatura.
- [Letto] fasce (`0x0010f548`): tipi 2/3 linee da 4/5 (`0x001ac2d8`, 2 s), 6 sforzo eroico (`0x001ab6d8`, 2 s), 0xb
  categoria completata (`0x00154a98`, 5 s), 0xc martelli (`0x0012e830`, 5 s), 1 mosse esaurite; dai fogli
  `Messages_Spell.png` e `Messages_Item.png`. Suoni `snd_spellcategory`, `snd_heroiceffort`, `snd_voice_heroiceffort`,
  `snd_cascade1..6` ([Ipotesi] quale per ogni cascata).
- [Letto] `0x00154a98`: l'obiettivo completato ha la spunta `img_button_act`; le gemme di quel tipo spariscono una volta,
  le nuove in arrivo non sono filtrate (`0x001a8570`).
- [Pianificato] le fasce anche in battaglia (`Messages.png`), che il porting ancora non disegna.

## Testi dei messaggi, schede della Bottega, registro e Cittadella (2026-12-17)

- [Letto] `0x00138c20` (`cMessageMenu`): il testo va in `str_message` (`font_button`) se la sua larghezza in quel carattere
  non supera 1300 (`0x00297fe8`), altrimenti in `str_message2` (`font_system`). Per il titolo la soglia è 400
  (`0x00297ff0`), con la seconda casella `str_heading2`: nel porting non è riprodotta. [Verificato in gioco] sull'avviso
  della Cittadella.
- [Letto] `0x0014a438` (schede «Altre info» della Bottega): descrizione a capo (`0x00229b18`) in 400 punti per l'oggetto
  indicato e 294 per quello in uso; un nome più largo di 320 (233) allarga di altrettanto scheda e descrizione.
  [Verificato in gioco] l'a capo della scheda in uso; [Da chiarire] le schede allargate non sono state confrontate.
- [Verificato in gioco] registro delle missioni: le righe vuote hanno il calice (`asset_qbutt0`), non l'icona del file.
- [Verificato] `bmp_cityfull` ha le ultime due righe quasi trasparenti; nel gioco sotto c'è il nero.

## Animazione di costruzione: correzione (2026-12-18)

- La «dissolvenza» vista il 2026-12-12 **è** l'effetto di `0x00107230`: nelle catture `bf0`–`bf2` la sagoma `icon_bld*` si
  ingrandisce attorno al proprio centro e sfuma, sopra l'edificio finito (che sta sullo sfondo). [Verificato] L'ipotesi
  sbagliata era la fusione additiva, non l'ingrandimento.
- [Letto] `0x00107230`: copia scalata centrata, colore `(curva << 24) | 0xFFFFFF` (`0x001072f0`–`0x00107300`,
  `0x00107454`): il valore 255→0 è l'opacità. Il decompilatore di Ghidra perde questo parametro.
- Porting: `BuildEffect` e `cCityMenu::TakeBuilt` (`decomp/menus/cCityMenu.cpp`), disegno in `port/main.cpp`.

- [Verificato] Corretto anche l'abbinamento fra edifici e figure: nella tabella a `0x002C01B0` non segue l'indice
  (0→`bld0`, 1→`bld2`, 2→`bld3`, 3→`bld1`, 4→`bld5`, 5→`bld6`, 6→`bld7a/b`, 7→`bld8`, 8→`bld4a/b`). Il porting le
  assegnava in ordine: con un eroe dalla Cittadella incompleta mostrava finiti gli edifici sbagliati.

### Confronto con il gioco (2026-12-18, breakpoint a `0x00107458`)

- [Verificato] Curve, durata e opacità coincidono: 41 fotogrammi (uno ogni 20 ms), opacità 255, 246, 237… come il
  porting. 255 è piena.
- [Verificato] La copia **non** ha le misure della figura a schermo: usa il ritaglio di `Assets.xml` (p. es. Tempio
  103×126 contro 234×297), posto nell'angolo del widget. A scala 1 sta in alto a sinistra, grande la metà. Corretto.
- Metodo: fermate le curve scrivendo nei controller (`menu+0x80`/`+0x84`: `+4` fine, `+0xC..+0x14` i tre valori).
- [Verificato] Forgia e Statue: il gioco apre subito il messaggio e disegna comunque la copia sotto; quella della Forgia
  sporge a destra della finestra, quelle delle Statue restano coperte. Il porting fa lo stesso.
