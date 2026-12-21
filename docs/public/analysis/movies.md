# Filmati

## File — [Verificato] sui dati
10 file `Assets/Movies/ps2/{PAL,NTSC}/*.pss` in `DATA.PAK`: cinque loghi/avvisi per standard. L'eseguibile PAL nomina solo
quelli `PAL/` (stringhe a `0x002e8f48`..`0x002e8f88`): i NTSC non sono usati.

| Filmato | Secondi | Audio (PAL e NTSC) |
|---|---|---|
| `Legal` | 10,0 | muto |
| `D3P_Logo` | 5,2 | 44100 Hz stereo |
| `I2_Logo` | 6,5 | 44100 Hz stereo |
| `VCS_Logo` | 6,0 | muto |
| `VE_logo` | 9,96 | 48000 Hz stereo |

Video MPEG-2: PAL 512×512 a 25 fotogrammi/s, NTSC 640×448 a 29,97. Audio nei pacchetti `0xBD` (4 byte di prefisso
`ff a0 00 00`): `SShd` (codifica 1 = PCM a 16 bit, frequenza, canali, interleave 512) e `SSbd`. `tools/movies.py` li
converte in MP4 (`analysis/movies/`, ignorata da Git).

## Riproduzione — [Letto] `0x00207220`, `0x001f3408`
- All'avvio, nell'ordine: `Legal`, `D3P_logo`, `I2_Logo`, `VCS_Logo`, `VE_Logo`; unico chiamante `0x002072b8`.
- `Legal` non si salta (terzo argomento 0); gli altri si saltano alla pressione (fronte di salita) su uno dei due pad.
- [Verificato] La sequenza parte solo se il globale a `gp-25980` (`0x002f6d74`) è 0. Lo scrive soltanto `main`
  (`0x00207368`, `main` = `0x002072f0`): vale 1 se un argomento della riga di comando è la stringa `loadfromdemo`
  (`0x002e8f98`). Quindi in un avvio normale i filmati partono sempre; con `loadfromdemo` si saltano.
- [Verificato] Lo schermo dell'avviso legale visto all'avvio in PCSX2 è il filmato `Legal`.

Le scene della storia («Atto 1»...) non sono filmati: sono immagini e testo con voce (`English/CutScenes/*.wav`), ridisegnate
da `tools/cutscene.py`.

## Porting
`[Verificato]` 2026-12-17: `port/Movies.cpp` legge i `.pss` originali (`analysis/pak/Assets/Movies/ps2/PAL/`), separa
video e audio con `decomp/PssFile` e decodifica il video con `decomp/Mpeg2` (nostro decodificatore MPEG-2, scritto dallo
standard: fotogrammi I/P/B, DCT di campo, predizione di campo, matrici e scansioni, quantizzatore non lineare; non
gestisce immagini a campo e dual prime, che questi cinque filmati non usano: nessun errore). Il fotogramma va a una
texture YUV (`SDL_PIXELFORMAT_IYUV`); il tempo è l'orologio a 25 fotogrammi/s, saltando i fotogrammi in ritardo.
Le tabelle dei codici (`decomp/Mpeg2Tables.inc`) sono generate dall'allegato B di ITU-T H.262 da `tools/mpeg2/tables_from_h262.py`.
`tests/test_mpeg2.cpp`: numero di fotogrammi (250, 130, 163, 150, 249) e audio di ogni filmato; con
`py -3.11 tools/movies.py --reference` confronta ogni fotogramma con ffmpeg: scarto medio al massimo 0,03 livelli,
massimo 6 (arrotondamenti della DCT inversa, invisibili). Non servono più i PNG di `tools/movies.py --frames`.
`[Verificato]` dal vivo: filmato Infinite Interactive a schermo nel porting. Prima: avviso sull'autosalvataggio,
controllo della memory card e titolo come descritto nel registro del 2026-12-13; le due schermate sulla memory card non
sono riprodotte (scelta: il salvataggio del porting non usa una memory card).
`[Da chiarire]` se il volume delle impostazioni valga per l'audio dei filmati (nel porting: pieno).

## Aperto
[Verificato dall'utente, 2026-12-17] La voce delle scene esiste solo in `English/CutScenes` e nell'originale resta in inglese in tutte le lingue: il porting fa lo stesso.
