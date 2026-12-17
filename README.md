# <img src="images/WARGSTONE%20logo%20dark.png" alt="Wargstone" width="600">

Reverse engineering e decompilazione di *Puzzle Quest: Challenge of the Warlords* (PS2, versione PAL `SLES_549.95`) e
programma nativo per PC (SDL3) che ne riproduce il comportamento.

Il repository **non contiene il gioco** né suoi file: per usare il programma serve una propria copia del disco.
È un progetto non ufficiale, senza legami con gli autori o l'editore del gioco.

## Stato
Il programma in `port/` è giocabile: campagna (mappa, viaggi, missioni, dialoghi, assedi, rune), battaglie, Cittadella
con i minigiochi, negozi, eroe nuovo, sfida a due, filmati d'avvio, musica e suoni, salvataggio. Menu, mappa, battaglia
e le principali schermate sono stati confrontati a schermo con l'originale in PCSX2.

Aggiunte rispetto all'originale:
- formato **16:9** per mappa, battaglie e minigiochi (le altre schermate restano in 4:3 fra bande nere);
- **cinque lingue** (inglese, francese, tedesco, italiano, spagnolo), cambiabili in qualsiasi momento;
- **menu delle opzioni** (F1) e tasti della tastiera riassegnabili;
- **salvataggio per PC**, un file per eroe, con copia di riserva;
- sfida a due con un pad per giocatore, turni a tempo più brevi e cursore distinto per il secondo giocatore.

Mancano tra l'altro un pacchetto pronto all'avvio (la preparazione dei dati è manuale) e una prova completa della
campagna lunga. Dettagli in [`docs/PORTING_PLAN.md`](docs/PORTING_PLAN.md).

## Requisiti
Provato solo su Windows 11.

- compilatore C++20 (llvm-mingw, clang), CMake 3.20 o successivo, Ninja;
- SDL3 3.4.22 (pacchetto `mingw`);
- Python 3.11;
- per preparare i dati: `chdman` (se l'immagine è un `.chd`), Java e
  [unluac](https://sourceforge.net/projects/unluac/) (versione e impronta in [`docs/TOOLS.md`](docs/TOOLS.md)).

## Compilazione
```sh
cmake -S . -B build -G Ninja -DCMAKE_PREFIX_PATH=<cartella di SDL3>
cmake --build build
ctest --test-dir build
```
Senza SDL3 si compilano solo la libreria `decomp/` e i test.

## Preparazione dei dati
Dalla radice del repository, in Git Bash. Tutto finisce in `analysis/`, ignorata da Git.

```sh
# 1. Immagine del disco (con un .iso si salta questo passo e si usa il file al posto di wargstone.bin)
mkdir -p analysis/image
chdman extractcd -i original/<gioco>.chd -o analysis/image/wargstone.cue -ob analysis/image/wargstone.bin

# 2. Contenuto di DATA.PAK, che in questa versione comincia al settore 600000
py -3.11 tools/pak.py analysis/image/wargstone.bin --offset $((600000*2048)) --extract analysis/pak

# 3. Immagini in PNG
py -3.11 tools/ps2_texture.py analysis/pak analysis/png

# 4. Script Lua
py -3.11 tools/decompile_lua.py analysis/pak analysis/lua_src --java <java.exe> --jar <unluac.jar>
```

L'estrazione non sovrascrive file già presenti. I filmati d'avvio si leggono direttamente dai file estratti al passo 2.

### Salvataggi (facoltativo)
Per continuare con i propri eroi si estrae il salvataggio da una memory card di PCSX2 (letta soltanto):

```sh
py -3.11 tools/ps2_memcard.py <card.ps2> --only BESLES-54995 --extract analysis/save/user
```

Il programma salva in file suoi nella cartella dell'utente (su Windows `%APPDATA%\Wargstone\Wargstone\saves`): un
file per eroe e uno per i record. Al primo avvio importa il salvataggio estratto qui sopra. La memory card non viene
mai scritta.

## Avvio
```sh
build/port/wargstone
```
Il programma cerca `analysis/` nella cartella corrente e sopra l'eseguibile. Opzioni: `--data CARTELLA` (la cartella con
`pak/`, `png/` e `lua_src/`), `--save FILE` (salvataggio PS2 da importare), `--saves CARTELLA` (dove tenere i salvataggi).

## Comandi
| Tastiera | Pad PS2 | Uso principale |
|---|---|---|
| W A S D, frecce | croce direzionale | menu, cursore |
| Spazio, Invio | croce | conferma, scegli |
| Esc, Backspace | triangolo | annulla, chiudi |
| F | quadrato | secondo comando della schermata |
| R | cerchio | «Altre info» |
| Q, E | L1, R1 | schede, inventario e missioni, incantesimi |
| 1, 3 | L2, R2 | |
| P | Start | pausa, menu |
| Tab | Select | |
| F1 | | opzioni del programma |
| Alt+Invio | | schermo intero |

Il significato di ogni tasto del pad è quello indicato a schermo. I tasti della tastiera si cambiano nella scheda
«Controlli» del menu F1; frecce, Invio, Esc e Backspace restano fissi.

Il menu F1 ha cinque schede: generale (lingua, filmati, uscita), video (schermo intero, sincronia verticale, formato),
suono (volumi), gioco (suggerimenti, salvataggio automatico) e controlli (vibrazione, tasti).

## Struttura
| Cartella | Contenuto |
|---|---|
| `decomp/` | logica del gioco ricostruita, senza dipendenze di piattaforma |
| `port/` | programma nativo |
| `tools/` | estrazione dei dati, analisi, confronto con PCSX2 |
| `tests/` | verifiche |
| `docs/` | documentazione |
| `third_party/` | Lua 5.0.2 (licenza MIT) |
| `original/`, `analysis/` | immagine del gioco e file estratti, non versionati |

## Documentazione
- [Piano e stato del porting](docs/PORTING_PLAN.md)
- [Roadmap](docs/ROADMAP.md), [decisioni](docs/DECISIONS.md), [registro di sviluppo](docs/DEVELOPMENT_LOG.md)
- [Architettura del gioco](docs/ARCHITECTURE.md), [eseguibile](docs/BINARY_ANALYSIS.md), [formati dei file](docs/FORMATS.md)
- [Strumenti e procedure](docs/TOOLS.md)
- [Analisi per modulo](docs/analysis/)

La decompilazione è funzionale: il codice riproduce il comportamento, non il binario. Nelle note `[Verificato]`,
`[Ipotesi]`, `[Pianificato]` e `[Da chiarire]` distinguono ciò che è stato controllato da ciò che è supposto.

## Licenza
[MIT](LICENSE), Copyright (c) 2026 SeventySixx. Vale solo per il contributo originale di questo progetto: non dà alcun
diritto sul gioco, sui suoi nomi, asset, testi, dati o codice, che restano dei rispettivi titolari, anche dove il
progetto ne ricostruisce il comportamento o li cita. Il codice in `third_party/` mantiene la propria licenza.
