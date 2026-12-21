# Formati dei file

Rilevazioni del 2026-12-05. Interi little endian a 32 bit.

## DATA.PAK — [Verificato] (`tools/pak.py`)
LBA 600000 dell'immagine, 176.091.136 byte.

Intestazione:

| Offset | Campo | Valore |
|---|---|---|
| `0x00` | byte dei dati di directory (tabella e nomi) | `0x1e686` |
| `0x04` | byte della tabella | `0xd80c` |
| `0x08` | versione ([Ipotesi]) | 1 |
| `0x0c` | offset della tabella | `0x800` |

I nomi (stringhe terminate da zero) seguono la tabella, da `0xe00c`; gli offset dei nomi sono relativi a quel punto.

Tabella, visitata in profondità:
- record di cartella, 5 parole: `{nome, numero di file, 0, numero di sottocartelle, 0}`; il primo è la radice;
- per ogni cartella: i record file `{nome, settore, byte}` (3 parole), poi le intestazioni contigue
  di tutte le sottocartelle, poi il contenuto di ciascuna nello stesso ordine.

I settori sono di 2048 byte, relativi all'inizio dell'archivio.

Verifica: 13.827 parole consumate esattamente, 4494 file, 68 cartelle, nessuna sovrapposizione.
I nomi di campo sono ricostruiti.

Cartelle radice: `Assets`, `English`, `French`, `German`, `Italian`, `Spanish`.

## Script `.lua`
- [Verificato] 537 file, tutti bytecode precompilato (`1B 4C 75 61`), con il percorso del sorgente.
- [Verificato] Byte di intestazione dopo la firma: `50 01 04 04 04 06 08 09 09 04`: Lua 5.0,
  little endian, `int` 4, `size_t` 4, istruzione 4, campi OP 6 / A 8 / B 9 / C 9, `lua_Number` 4 byte.
- [Ipotesi] `lua_Number` è `float` (le costanti lette come `float` si ritrovano nel decompilato).
- [Verificato] Informazioni di debug presenti: numeri di riga in tutte le 3766 funzioni, 8054 variabili locali
  con nome (`tools/lua50_chunk.py`, che consuma per intero ogni file).
- [Verificato] I nomi di 161 delle 191 funzioni di `LUA_API.md` compaiono negli script (ricerca testuale).

## File `.xml`
Non sono XML testuale: formato binario. Lettore del gioco `cXMLFile` (caricatore `0x001f2dd0`, rilocazione
`0x002a8958`); lettori nostri `tools/xml_binary.py` e `decomp/BinaryXml`.

| Posizione | Contenuto |
|---|---|
| `0x00` | `u32`: posizione del blocco delle stringhe, relativa ai dati |
| `0x04` | `u32`: lunghezza dei dati |
| `0x08` | dati: nodi, poi stringhe UTF-16LE terminate da zero (indicate per posizione in byte) |
| dopo i dati | seconda copia identica del blocco delle stringhe, che il gioco non legge |

- [Verificato] Un elemento è un'intestazione di `0x18` byte (`u32` nome, `u32` numero di figli, resto ricalcolato al
  caricamento), una tabella di 8 byte per figlio (`u32` tipo, `u32` puntatore) e i dati dei figli in sequenza: tipo 1
  attributo (`u32` nome, `u32` valore), 2 elemento (ricorsivo), 3 testo (`u32`). La radice è il documento.
- [Verificato] `tools/xml_binary.py --check`: 3446 file letti senza errori (61 vuoti); in tutti i nodi finiscono dove
  iniziano le stringhe e la coda è uguale al blocco delle stringhe.

## Salvataggio `BESLES-54995` — [Verificato] (`decomp/HeroSave`), 2026-12-07
File nella cartella `BESLES-54995` della memory card (90.872 byte), estratto con `tools/ps2_memcard.py`.

| Offset | Campo |
|---|---|
| `0x00` | `0x3f3` ([Ipotesi] versione del file) |
| `0x04` | CRC-32 (polinomio `0xedb88320`) di tutto ciò che segue l'intestazione |
| `0x08` | byte che seguono l'intestazione (90.860) |
| `0x0c` | 11 blocchi da 8260 byte: byte usati (4), nome di 32 caratteri UTF-16 (64), dati (`0x2000`) |

Il blocco 0 si chiama `Settings` (impostazioni, non ancora decodificate); gli altri dieci sono gli eroi, con il loro
nome. Un blocco libero ha zero byte usati.

### Salvataggio del porting — `port/PcSave` (D-014, non è un formato del gioco)
`hero-N.wshero` (uno per eroe, `N` progressivo e mai riusato) e `records.wshs`. Interi a 32 bit little-endian: `WGSV`,
versione 1, tipo (1 eroe, 2 record), posto nell'elenco, byte del contenuto, contenuto, CRC-32 di tutto ciò che precede.
Il contenuto è il record dell'eroe descritto sotto, invariato, o i 4720 byte della tabella del giocatore singolo.
Accanto: `.bak` la versione di prima, `.bad` un file rovinato messo da parte, `.deleted` un eroe cancellato. La
presenza di `records.wshs` indica che l'importazione dal salvataggio PS2 è fatta.

### Record dell'eroe — [Letta] `0x0018e540` (scrittura), offset di `cHero`
Campi senza allineamento. Un elenco è un conteggio a 32 bit seguito dalle voci; una stringa è una lunghezza a 16 bit
seguita da caratteri UTF-16; un codice sono 4 caratteri.

| Ordine | Campo (offset) |
|---|---|
| 1 | versione `0x10004`; identificativo, 8 byte (`+0xb8`); nome (`+4`); ritratto (`+8`); variante (`+0xc`) |
| 2 | 7 abilità (`+0x34`); vita massima, livello, esperienza, vita, 4 mana (`+0x50`..`+0x6c`) |
| 3 | professione e suo indice (`+0x1a8`, `+0x1ac`); oro (`+0x80`); battaglie, vittorie, ?, punti abilità (`+0x1ae`..`+0x1b4`) |
| 4 | incantesimi di classe (`+0xd0`, 12 byte: codice, equipaggiato, sbloccato, livello, origine) |
| 5 | per mostro: battaglie e vittorie (`+0x100`); inventario, 1 = indossato (`+0xe0`); missioni concluse (`+0xf0`: tentativi e successi, `docs/analysis/quests.md`); città e punti della mappa (`+0x110`, 12 byte) |
| 6 | luogo attuale (`+0x1b8`); `+0x1e0`, `+0x1e4`, `+0x1e8`; missioni attive (`+0x1bc`) e, se ce ne sono, 28 byte (`+0x227`) |
| 7 | rovine, due elenchi da 20 byte (`+0x1f4`, `+0x204`); ultimo incontro (`+0x1ec`, `+0x1f0`); incontri (`+0x214`) |
| 8 | `+0x120` (mostri prigionieri); cavalcature con livello (`+0x130`) e indice di quella in uso (`+0x1a0`) |
| 9 | premi (`+0x140`); dicerie (`+0x150`); edifici della cittadella (`+0x190`, 9 byte; il primo è la Segreta), `+0x19c`; compagni (`+0x160`); rune per la forgia (`+0x170`); avvisi da 50 byte (`+0x180`); `+0x1a4`; abilità comprate al Tempio (`+0x248`) |

Verifica sul salvataggio dell'utente: il record (4280 byte) si consuma esattamente e riscritto è identico byte per byte;
CRC e lunghezza tornano; abilità, livello, incantesimi, oggetti indossati, cavalcatura, compagni e vita massima sono
quelli visti in battaglia; le somme per mostro danno le battaglie e le vittorie dell'eroe.

[Ipotesi] `0x0018f4c8` è la lettura corrispondente (non ancora letta). `0x00197188` e `0x00193e90` scrivono e leggono
invece una seconda forma dell'eroe, a campi di bit con controllo XOR a 16 bit (`0x001878d0`): non è quella del file;
[Da chiarire] a cosa serva.

## Immagini (`.png`, `.jpg`, `.bmp`, `.tga`) — [Verificato] (`tools/ps2_texture.py`), 2026-12-08
Non sono i formati indicati dal nome. Testata di 10 byte: larghezza, altezza, larghezza logica, altezza logica (u16),
due byte `01 01`; poi `larghezza x altezza` indici a 8 bit nell'ordine della memoria del GS (swizzle PSMT8); poi 256
colori RGBA (ordine CSM1: bit 3 e 4 dell'indice scambiati; alfa pieno `0x80`). Tutte le 309 immagini si convertono.
Un'immagine logica più grande di quella salvata va ingrandita (il fondo di battaglia: 512x512 per 1024x1024).

## Caratteri — [Verificato] (`tools/battle_screen.py`), 2026-12-09
- `Assets/Fonts/<nome>.xml` (XML binario) con l'immagine omonima: `FontData` (`height`, `numchars`, `mincode`,
  `maxcode`) e un `Glyph` per segno (`code`, `x`, `y`, `width`, `height`, `leading`, `trailing`). La versione in
  `Fonts/ps2/` sostituisce l'omonima (le altre sono vuote).
- `<Lingua>/ps2/Font.xml` e `<Lingua>/StartupFont.xml` assegnano a ogni nome (`font_system`, `font_gold`...) il file, il
  colore (che moltiplica l'immagine) e `yoffset`. Le voci di `StartupFont.xml`, caricate prima, non vengono sostituite:
  [Verificato] in memoria per `font_button`.
- [Letto] `0x0022ce78`, `0x0022cb10`: nessuna scalatura (`pointsize` non conta per questi caratteri); (x, y) è l'angolo in
  alto a sinistra. Il primo segno avanza di `leading + trailing`; i successivi arretrano di `leading` e avanzano di
  `trailing`; nella larghezza l'ultimo conta `width - leading`. Centro e destra: x meno metà o tutta la larghezza.

## Altri
Per estensione: png 242, wav 89, jpg 48, ogg 25, bmp 17, pss 10, nam 10, ini 4, tga 2, txt 1, ico 1,
srx 1 (`Assets/Resources/StandardData.srx`, [Da chiarire]). Contenuti non analizzati.

## Suoni (`.wav`, `.ogg` in `DATA.PAK`)
ADPCM PS2 mono; `.wav` con intestazione di 12 byte (frequenza, 16/28, blocchi), `.ogg` senza intestazione a 44100 Hz. Vedi `docs/analysis/audio.md`.

## Filmati (`.pss` in `DATA.PAK`)
Program stream MPEG-2; audio PCM a 16 bit nei pacchetti `0xBD` (`SShd`/`SSbd`, canali alternati ogni 512 byte). Vedi `docs/analysis/movies.md`.

## Classifiche dei record (`Single.pqhiscore`, `Multi.pqhiscore`)

`[Letta]` `cHiScoreTable` (`0x001d6580`, `0x001d6a78`, `0x001d7a08`): 4720 byte, 20 voci da 236, dalla più alta; il gioco
salva il blocco così com'è. Tabelle in memoria a `0x002fd2d0` (singolo) e `0x002fe638` (multigiocatore).

| Offset | Contenuto |
|---|---|
| `+0` | 1 byte, voce usata |
| `+4` | punteggio (int) |
| `+8` | nome dell'eroe, UTF-16, 64 byte |
| `+0x48` | nome della classe, 64 byte |
| `+0x88` | nome dell'avversario, 64 byte |
| `+0xc8` | int livello (`cHero+0x54`) |
| `+0xcc` | data come testo, 32 byte |

`[Verificato]` nel salvataggio `BESLES-54995` la tabella del giocatore singolo sta a offset 228 del file (4720 byte,
dentro il primo blocco, coperta dal CRC); quella multigiocatore non c'è.

`[Verificato]` sulla voce in memoria dopo una sfida a due (2026-12-12). La voce si crea a fine battaglia (`0x0015b3e8`),
tranne che nei modi 1, 2, 6, 7, 8. 
`[Letta]` il punteggio (`0x001598c0`): se l'eroe ha perso `500 - danni subiti + 25*passi`; se ha vinto
`(100 - giri)*15 + 1000 + 250*passi - 4*danni`, più per ogni nemico `100*incantesimi + 250*(differenza di livello) +
3*(differenza di vita massima) + 100*livello ± 150`, poi un terzo (facile) o due terzi (normale), fra 1 e 9999.
`[Ipotesi]` la seconda stringa (`+0x88`) è l'altro contendente.
Modulo `decomp/cHiScoreTable`, test `tests/test_hiscore.cpp`.
