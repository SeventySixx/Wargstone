# Analisi dei binari

Rilevazioni del 2026-12-05. Gli offset sono nel file indicato; gli indirizzi sono virtuali.

## Hash — [Verificato] (`tools/hash_files.py`)
| File | Byte | CRC32 | MD5 | SHA-1 | SHA-256 |
|---|---|---|---|---|---|
| CHD originale | 99385300 | `ac221db8` | `4816ea73b64835dc5743181eac326363` | `5fea415dd3bc43eaf12021b0addb134e074a073a` | `43a10adeee4b9069453cd20cbceac1a5bafa6181e1beaa2ac0f566b6e34089c9` |
| Immagine ricostruita | 1425866752 | `fab5d63c` | `60223097b5060bb03941d0ab22f8d012` | `f8c0a3798b3f83b3012a774acee128d2489a0689` | `040ebd8c2e6e2888723e974682f2e3bda107ee0c006975b2c913bd64d7d1d33b` |
| `SLES_549.95` | 2081468 | `44441ea7` | `c6f84db8a3f3343a678f763a9a32957c` | `fd72dc5390935d0669512ff86dbab8ae4242a678` | `dd6ccc983a43baf5b842f9850db672052607f38c6fc3a1406e37542fc3641cb9` |

## Contenitore CHD — [Verificato] (`chdman info -v`, `chdman verify`, chdman 0.289)
- `original/Puzzle Quest - Challenge of the Warlords (Europe) (En,Fr,De,Es,It).chd`, CHD v5.
- Verifica degli SHA-1 raw e complessivo superata (integrità interna del CHD).
- SHA-1 dichiarato `3b297cd578b80b54e9c65994b3cc967459c1c229`, data SHA-1 `29018e9d68418429b248d823d2bbefcbef05ae64`.
- Metadato `CHT2`: una traccia, `MODE1`, 696224 frame.

## Immagine e supporto
- [Verificato] `chdman extractcd` produce una traccia `MODE1/2048` di 696224 settori.
- [Verificato] PVD a LBA 16: system id `PLAYSTATION`, 696224 blocchi da 2048 byte, data di creazione `2007101512000000`.
- [Verificato] Descrittori `BEA01`/`NSR02`/`TEA01` a LBA 18-20; tag 2 (Anchor UDF) a LBA 256.
- [Verificato] Il disco originale è un DVD-5 (scheda Redump).
- [Ipotesi] Il CHD è stato creato in modalità CD (metadato `CHT2`).
- [Verificato] Dimensione, CRC32, MD5 e SHA-1 coincidono con la scheda
  [redump.info/disc/15590](https://redump.info/disc/15590) (consultata il 2026-12-05, stato del dump `Verified`).

## Identificazione
- [Verificato] `SYSTEM.CNF` (LBA 281): `BOOT2 = cdrom0:\SLES_549.95;1`, `VER = 1.00`, `VMODE = PAL`.
- [Verificato] Da Redump: seriale SLES-54995, regione Europe, lingue En, Fr, De, Es, It,
  edizione Original, versione 1.00, data EXE 2007-10-12.

## Filesystem (`tools/iso9660.py`)
Colonne: tipo, LBA, byte, percorso. Albero ISO 9660; l'albero UDF non è stato confrontato.

```
D     262         632 MODULES
F     281          56 SYSTEM.CNF
F     282     2081468 SLES_549.95
F    1299       33521 MODULES/CDVDSTM.IRX
F    1316       29852 MODULES/IOMGR.IRX
F    1331      278353 MODULES/IOPRP310.IMG
F    1467       30085 MODULES/LIBSD.IRX
F    1482      103677 MODULES/MCMAN.IRX
F    1533        7713 MODULES/MCSERV.IRX
F    1537       45925 MODULES/PADMAN.IRX
F    1560        9161 MODULES/SDRDRV.IRX
F    1565        5217 MODULES/SIO2MAN.IRX
F  600000   176091136 DATA.PAK
```

## Eseguibile principale: `SLES_549.95` (`llvm-readelf -h -l -S -s`)
- [Verificato] ELF32 little endian, `EXEC`, MIPS, flag `0x20924001` (noreorder, eabi64, 5900, mips3).
- [Verificato] Entry point `0x0023b308`.
- [Verificato] Un segmento `LOAD`: offset `0x1000`, vaddr `0x00100000`, filesz `0x1f7cc4`, memsz `0x2913fc`, RWE.
- [Verificato] Nessuna tabella dei simboli; sezione `.comment` assente.

| Sezione | Indirizzo | Offset | Dimensione |
|---|---|---|---|
| `.text` | `0x00100000` | `0x001000` | `0x1bd200` |
| `.vutext` | `0x002bd200` | `0x1be200` | `0x002f10` |
| `.data` | `0x002c0180` | `0x1c1180` | `0x012020` |
| `.rodata` | `0x002d2200` | `0x1d3200` | `0x021fcc` |
| `.gcc_except_table` | `0x002f4200` | `0x1f5200` | `0x001090` |
| `.sdata` | `0x002f5300` | `0x1f6300` | `0x0029c4` |
| `.sbss` | `0x002f7d00` | `0x1f8d00` | `0x000381` |
| `.bss` | `0x002f8100` | `0x1f8d7f` | `0x0992fc` |

Presenti anche `.reginfo`, `.DVP.ovlytab`, `.DVP.ovlystrtab` e sette sezioni `.DVP.overlay..*`
([Ipotesi] microcodice VU).

## Linguaggio e compilatore (offset in `SLES_549.95`)
- [Verificato] Sezione `.gcc_except_table`.
- [Verificato] Nomi RTTI in formato g++ v2, ad es. `13cGraphicAsset` (`0x1ea6d8`);
  classi di supporto `__si_type_info` (`0x1edfe0`) e `__user_type_info`.
- [Verificato] Stringhe `boost::bad_weak_ptr` (ad es. `0x1d3210`).
- [Ipotesi] C++ compilato con GCC 2.x per EE (probabilmente la serie 2.95).
- [Da chiarire] Versione esatta, distributore (Sony ee-gcc o SN Systems ProDG), opzioni di compilazione.

## Librerie
- [Verificato] Lua 5.0.2 (stringa di copyright a `0x1ef0d0`).
- [Verificato] Marcatori Sony `PsII...3100`: libgraph, libdma, libpad, libmc, libscf, libmpeg, libipu, libcdvd, libsdr, libkernl.
- [Verificato] Boost (stringa sopra). [Da chiarire] Versione.
- [Verificato] Moduli IOP in `MODULES/`; marcatore 3100 in tutti gli `.IRX` tranne `IOMGR.IRX`.
- [Ipotesi] SDK Sony 3.1.

## Nomi originali recuperabili
- [Verificato] 198 nomi di classe semplici in formato RTTI (esclusi template e nomi qualificati).
  Elenco locale in `analysis/rtti_names.txt`.
- I nomi di classe sono originali; l'associazione con vtable e funzioni è ancora da fare.

## Riproduzione
Vedi `docs/TOOLS.md`.

## Analisi automatica con Ghidra (2026-12-05)
Ghidra 12.2 con ghidra-emotionengine-reloaded v2.1.39, opzioni predefinite.
Rapporto: `tools/ghidra/ExportAnalysisReport.java`, output in `analysis/ghidra_report/`.

| Misura | Valore |
|---|---|
| Linguaggio | `r5900:LE:32:default` |
| Byte di `.text` | 1.823.232 |
| Disassemblati come istruzioni | 1.767.572 (96,9%) |
| Compresi in funzioni | 1.742.216 (95,6%) |
| Funzioni riconosciute | 5816 |
| Decompilazioni non completate (limite 30 s) | 0 |
| Segnalibri `Bad Instruction` | 11 |

- [Da chiarire] Contenuto della parte di `.text` non coperta, causa degli 11 errori e dell'avviso `GP Global Register Set`.
- [Da chiarire] Il completamento della decompilazione non dimostra che il risultato sia corretto.
- [Verificato] I sette overlay DVP non sono stati analizzati (`not byte-mapped, skipping`).

### RTTI e vtable
- [Verificato] 198 nomi: 190 in `.rodata`, 8 in `.sdata`; tutti hanno almeno un riferimento da una funzione.
- [Verificato] Vtable con voci di 8 byte; la prima è `{0, funzione typeinfo}`, seguono i metodi virtuali.
  Il codice assegna al vptr l'indirizzo della prima voce: `0x002c74f8` per `cBuyStatsMenu`
  (istruzioni a `0x001000fc` e `0x0010019c`), `0x002c75d8` per `cCampaignPopupMenu`.
  Corregge la prima descrizione (commit `2514503`), che ipotizzava una voce nulla iniziale.
- [Ipotesi] È il formato vtable di g++ 2.x senza `-fvtable-thunks`, coerente con l'RTTI v2.
- [Ipotesi] 196 nomi hanno una vtable candidata (eccezioni: `VectorN`, `MatrixMxN`).
  L'euristica include anche le funzioni typeinfo delle classi derivate, che citano il nome della base
  (es. `cMessageMenu`): l'associazione classe-vtable va ancora disambiguata.

### Gerarchia delle classi (`tools/class_hierarchy.py`)
- [Verificato] `0x0023f518` registra `(nodo, nome, nodo_base)`; `0x0023f538` registra `(nodo, nome)`.
- [Ipotesi] Corrispondono ai supporti `__rtti_si` e `__rtti_user` di g++ 2.x (nomi ricostruiti).
- 211 classi, 134 con una base, tutte le basi risolte. Nessuna registrazione con basi multiple
  individuata tra le chiamate con un nome di classe come secondo argomento.
- 193 classi con una vtable; tutti i 193 indirizzi sono materializzati dal codice. 18 senza.
- Limite: scansione lineare senza analisi dei salti; la fine di una vtable è la prima voce
  il cui puntatore non è in `.text`.
- Albero in `CLASS_HIERARCHY.md`; dati completi (con indirizzi dei metodi) in `analysis/classes.json`.

### Simboli importati in Ghidra (2026-12-05)
`tools/ghidra_symbols.py` + `tools/ghidra/ApplyClassSymbols.java`: 193 etichette `vtable`,
987 funzioni nominate (776 metodi virtuali, 211 funzioni typeinfo), 1 funzione condivisa solo commentata.

| Nome in Ghidra | Origine |
|---|---|
| Classe (`cHero`, ...) | originale (RTTI), senza il prefisso di lunghezza |
| `vtable` | ricostruito |
| `vfNN` (voce NN della vtable; la 0 è typeinfo) | ricostruito |
| `typeinfo_fn` | ricostruito |

- La classe di un metodo è la più alta della catena con lo stesso puntatore nello stesso slot:
  è il punto in cui compare, [Ipotesi] che coincida con la classe che lo definisce.
- [Verificato] 196 di queste funzioni non erano state disassemblate dall'analisi automatica.
- Dopo l'importazione: 6012 funzioni, istruzioni 1.773.804 byte (97,3% di `.text`),
  corpi di funzione 1.748.448 byte (95,9%), 0 decompilazioni non completate.

## Collegamento C++ / Lua (`tools/lua_bindings.py`)
- [Verificato] La funzione a `0x001b2e30` registra 191 globali: per ciascuna chiama `0x0024acc0` (L, nome),
  `0x0024ae00` (L, funzione, 0) e `0x0024b198` (L, -10001). Elenco in `LUA_API.md`.
- [Ipotesi] I tre supporti sono `lua_pushstring`, `lua_pushcclosure`, `lua_settable` di Lua 5.0
  (`-10001` è `LUA_GLOBALSINDEX`).
- Il 192esimo nome in maiuscolo, `LUA_PATH`, non è registrato da questo schema.
- Altre 6 chiamate a `0x0024ae00` non seguono lo schema; [Da chiarire], non analizzate.
- In Ghidra le funzioni si chiamano `luaapi_<NOME>`: il nome Lua è originale, il prefisso è nostro,
  il nome C++ è ignoto.

Le scritture dell'oro verificate in esecuzione sono in `analysis/hero_gold.md`.

### Osservazioni su `luaapi_ADD_GOLD` (decompilato, non verificato in esecuzione)
- Controlla due argomenti numerici e segnala `arg N is not an integer`.
- Somma all'intero a offset `+0x80` di un oggetto e lo limita a 99999
  ([Ipotesi] oro dell'eroe).
- Esegue una chiamata virtuale con `delta` a `+0x48` e puntatore a `+0x4c` della vtable (voce 9),
  coerente con il formato a 8 byte; il vptr è letto a offset `+0xac` dell'oggetto.
