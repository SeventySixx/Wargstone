# Dati di gioco e combattenti

Codice: `decomp/GameData.{hpp,cpp}` (usa `BinaryXml`, formato in `../FORMATS.md`).

## File letti
| Cartella | File | Contenuto usato |
|---|---|---|
| `Assets/Monsters` | 60 | livelli, abilità, resistenze, incrementi per livello, vita, premi, oggetti, incantesimi |
| `Assets/Items` | 160 | posizione e tabella dello script |
| `Assets/StatusEffects` | 17 | durata, numero di copie, tabella dello script |
| `Assets/Professions` | 4 | vita per livello |
| `Assets/Spells` | 130 | costi e attesa (`SpellTable`, vedi `spells.md`) |

## Costruzione del mostro
| Indirizzo | Ruolo |
|---|---|
| `0x0019b3e8` | lettura del file del mostro (offset in `GameData.hpp`); `base` almeno `min`, `levelto` almeno `max` |
| `0x0019af28` (`cMonster::vf03`) | applica il livello |
| `0x00186ca8` (`cCharacter::vf05`) | valori di inizio battaglia |
| `0x001868e0`, `0x00186930`, `0x001a7120` | abilità e valori derivati |
| `0x001a5230` | mana iniziale |

- [Letto] Livello: senza forzatura è `min(richiesto, levelto)`; se supera il livello base, a ogni abilità e alla vita si
  aggiunge `(livello - base) x incremento`, troncato.
- [Letto] Inizio battaglia, con `s(i)` = abilità `i` dopo gestori e bonus temporanei (massimo 999): vita massima =
  vita + `s(morale) x 3 / 2`; mana massimo = `25 + (s(elemento) + 1) / 2`; mana iniziale = 1 se `s` < 5, 2 se < 10, 3
  se < 16, 4 se < 23, 5 se < 31, poi `(s - 30) / 10 + 5`.
- [Letto] Resistenza = base del file + gestori + temporanea + `s(morale) / 20`, limitata a 0..100 (ricalcolo
  periodico `0x001634e0`, vedi `spells.md`).

## L'eroe
| Indirizzo | Ruolo |
|---|---|
| `0x00189228` (`cHero::vf05`) | oggetti indossati (`+0xe0`) negli slot `+0x88`, poi `cCharacter::vf05`, poi la professione |
| `0x00193a98` (`cHero::vf09`) | oltre a quanto fa `cCharacter`, esegue `OnStartBattle` dei compagni (`+0x160`) |
| `0x00166268` | preparazione della battaglia: resistenze e bonus della cavalcatura |

- [Letto] Vita massima dell'eroe = come per il mostro (base `+0x84` + morale x 3 / 2) + `livello x vita per livello`
  della professione (indice `+0x1ac`).
- [Letto] Cavalcatura (indice `+0x1a0` nell'elenco `+0x130`, voci con codice del mostro e livello): all'abilità `stat`
  del file si somma, come abilità temporanea, `addstat + (livello / addlevel) x addperlevel`.
- [Letto] Compagni: si attivano solo a inizio battaglia e solo contro certi tipi di mostro (`CHECK_TYPE`), per
  esempio `NDKH` toglie 10 di vita ai non morti, `NSER` e `NKHA` danno +10 in battaglia.

## Script
`decomp/BattleSetup.{hpp,cpp}` prepara eroe e mostro dai file e carica oggetti, compagni, incantesimi ed effetti.

| Funzione Lua | Indirizzo | Comportamento |
|---|---|---|
| `CHECK_TYPE` | `0x001be448`, `0x0019b338` | 0 per chi ha il controllo; per il mostro 1 se il nome è uno dei suoi tipi (o vuoto) |
| `HANDLE_SPELL_COST` | `0x001c0aa8` | sottrae il costo del lancio in corso e lo segna pagato |
| `NOTIFY_OF_FREE_SPELL` | `0x001c1350` | segna pagato senza sottrarre |
| `DELETE_GEM` | `0x001be630`, `0x001a9570` | svuota la cella, senza premi |
| `SET_INPUT_DATA`, `GET_INPUT_DATA` | `0x001c17d0`, `0x001bf2e8` | bersaglio scelto (vettore `0x002f9120`) |

- [Letto] `GET_ENEMY` e `GET_GEM` con argomenti non numerici non restituiscono valori e lo script continua: serve a
  `SKLO` e `SDDI`, che passano variabili inesistenti (difetto degli script originali, vedi `../GAME_BUGS.md`). Le altre funzioni nostre in quel
  caso interrompono ancora lo script. [Da chiarire] se il confronto dei tipi distingue le maiuscole.
- [Letto] `GET_ITEM` (`0x001bf370`) e `SET_ITEM` (`0x001c1890`) agiscono sulle 4 caselle `+0x88`, usate da `SDUP` per
  copiare un oggetto del nemico. [Verificato] casella = posizione dell'oggetto: testa 0, corpo 1, arma 2, vario 3
  (record dell'oggetto `+0x14` in memoria, 160 su 160). I gestori degli oggetti si eseguono in ordine di casella.
- [Da chiarire] La casella delle rune.
- [Pianificato] Le funzioni dei quest.
- [Da chiarire] il formato di `GET_INPUT_DATA` quando è il giocatore a scegliere la gemma.

## Premi di vittoria
| Indirizzo | Ruolo |
|---|---|
| `0x00164e30` | a fine partita: `OnVictory` per chi è vivo, `OnDefeat` per chi è morto |
| `0x00159710` | premio base dal mostro (`cMonster` vf14 esperienza, vf15 oro) e correzioni |
| `0x00159618`, `0x001596a8` | correzioni per livello e difficoltà |
| `0x00159ca0` (`cVictoryMenu`) | somma il premio e il bonus all'eroe |

- [Letto] Premio, solo se l'eroe ha vinto: oro e poi esperienza estratti nell'intervallo del mostro, estremi compresi
  (`0x00208548`). Se l'eroe supera il mostro di `n = livello eroe - livello mostro - 2` livelli con `n >= 1`, il premio
  diventa `(10 - n)` decimi (un decimo da `n = 10`). Poi `+ 5% x` campo `+0x30` dell'oggetto dei turni, e difficoltà
  (0: tre quarti, 2: cinque quarti).
- [Letto] Il premio passa da `OnReceiveGold` e `OnReceiveXP` e si somma (massimo 99999); poi il bonus
  `premio x curva dei bonus(astuzia) / 100`, calcolato sul premio prima degli oggetti e passato dagli stessi gestori.
- [Letto] Oro ed esperienza raccolti sul tabellone sono già nel personaggio; il record del giocatore (`+0x1c`, `+0x20`)
  conserva i valori iniziali per mostrarli. Non si è visto codice che li tolga in caso di sconfitta.
- [Da chiarire] Quando il campo `+0x30` è diverso da zero. La funzione `0x001598c0` calcola a fine battaglia un altro
  numero (1..9999), non assegnato come oro o esperienza: [Ipotesi] un punteggio.
- [Verificato in gioco, 2026-12-07] Vittoria su `MSCO` livello 30 (eroe livello 30, astuzia 12, difficoltà 1, campo
  `+0x30` nullo). Schermata a `0x002FA0D0`: oro `+0x4c` = 27, esperienza `+0x50` = 38, bonus `+0x54` = 13 e `+0x58` = 18,
  cioè il 49% troncato; i premi stanno negli intervalli 20-60 e 35-60. L'eroe passa da 10121 a 10161 oro e da 21261 a
  21317 esperienza, la somma esatta. L'utente ha visto a video 14 (oro raccolto in battaglia), 27 e 13.
- Non provati in gioco: riduzione per livello, difficoltà 0 e 2, `OnVictory` con effetti, sconfitta.

## Verifica
- [Verificato] `build/check_scripts.exe` esegue gli script di 130 incantesimi, 160 oggetti, 10 compagni, 17 effetti e
  carica i 60 mostri senza errori. Non controlla i risultati.
- [Verificato] Il replay esegue ora il `CastSpell` vero dei lanci registrati e confronta mana, attesa, vita ed effetti:
  tutti uguali. Gli oggetti a probabilità sono esclusi dal confronto (il tiro non è registrato).
- [Verificato in gioco, 2026-12-07] Eroe `PKNI` di livello 30 su `MWLF` di livello 4: acqua 9 + 2 temporaneo, vita
  massima 137, mana massimi `31,30,30,31`, mana iniziale `3,3,3,3`, come calcolato.
- [Verificato in gioco, 2026-12-07] `MSCO` al livello 30, letto dalla memoria: abilità `11,10,5,4,21,8,4`, vita massima
  135, mana massimi `31,30,28,27`, uguali al calcolo; mana iniziale `3,3,2,1` come nella registrazione di battaglia.
- [Verificato] `build/check_monsters.exe analysis/board_*.txt`: i due mostri presenti nelle registrazioni (`MSCO` e
  `MOGR`, livello 30) coincidono in vita massima, mana massimi e oggetti.
- Non ricostruiti: la creazione e la crescita dell'eroe (il suo stato viene dal salvataggio, quindi anche il passaggio di
  livello), la scelta del livello del mostro all'incontro e la cattura.
