# Architettura del gioco

Quadro preliminare ricavato da stringhe e filesystem (2026-12-05). Le evidenze con offset
sono in `BINARY_ANALYSIS.md`. Le funzioni analizzate finora sono descritte in `analysis/` (cartella di `docs/`).

| Area | Stato | Contenuto |
|---|---|---|
| Disco | [Verificato] | `SLES_549.95`, `MODULES/` (IOP), `DATA.PAK` (176.091.136 byte, LBA 600000) |
| Linguaggio | [Ipotesi] | C++ (GCC 2.x) |
| Scripting | [Verificato] | Lua 5.0.2 incluso; uso nella logica di gioco [Ipotesi] |
| Dati XML | [Verificato] | classe `cXMLFile`, percorso `%s\ps2\ps2.xml` |
| Video | [Ipotesi] | filmati PSS (`Assets\Movies\ps2\%s.pss`), libmpeg/libipu |
| Formato `DATA.PAK` | [Verificato] | albero di cartelle, 4494 file (`FORMATS.md`) |

## Classi (nomi originali da RTTI) — [Verificato] i nomi, [Ipotesi] i ruoli
- Menu: `cMainMenu`, `cMapMenu`, `cSpellGameMenu`, ...
- Gestori: `cTurnManager`, `cGridManager`, `cAIManager`, `cQuestManager`, `cScriptManager`, ...
- Gemme: `cGemMovement` e derivate
- Livello di base: `cSageAssetSystem`, `cSageResourceSystem`, `SageGamepad`
- Rete: `nwTransport`, `cMultiplayerMenu`, `cMPAddress`

## Ipotesi da verificare
- "Sage" è il nome di un motore o framework interno.
- Il codice condivide una base con la versione PSP (classe `cMemStickMenu`).

## Gerarchie principali (vedi `CLASS_HIERARCHY.md`)
Le relazioni di ereditarietà sono ricavate dall'RTTI; i ruoli sono [Ipotesi] basate sui nomi.

| Base | Contenuto |
|---|---|
| `cSageMenu` | schermate di menu del gioco |
| `cWindow` | controlli dell'interfaccia (pulsanti, liste, barre) |
| `cAsset` | risorse grafiche e audio |
| `cFeature` | elementi della mappa (città, strade, rovine, incontri) |
| `cCharacter` | `cHero`, `cMonster` |

## Interfaccia di scripting
[Verificato] Il C++ espone 191 funzioni a Lua (`LUA_API.md`): combattimento e griglia, missioni
(`QUEST_*`), tutorial (`TUTORIAL_*`). [Verificato] Gli script che le usano stanno in `DATA.PAK`: oggetti, missioni, incantesimi,
incontri, effetti di stato e riconoscimenti (Lua precompilato).

### Contratto tra motore e script (`SCRIPT_INTERFACE.md`)
- [Verificato] 161 delle 191 funzioni sono chiamate dagli script, per 6262 chiamate; 315 controlli di argomento nel C++,
  con posizioni contigue e un solo tipo per posizione.
- [Verificato] Gli script definiscono 89 funzioni evento `On...`.
- [Verificato] Numero di argomenti diverso dalla posizione più alta controllata in 7 funzioni:
  `ADD_ANIMEFFECT_TO_GRID`, `ADD_EFFECT_TO_CHARACTER`, `ADD_EFFECT_TO_GRID`, `QUEST_COMPLETE_PART`,
  `QUEST_MESSAGE_CALLBACK`, `QUEST_SET_VISIBILITY`, `SUBTRACT_MANA_AIR`.
  [Da chiarire] Argomenti facoltativi o errori negli script: va letto il codice C++.
- [Verificato] I nomi `OnTutorial_*`, `OnAddAward`, `OnRemoveAward` e `OnUseMana` non compaiono come stringhe nell'eseguibile.
  [Da chiarire] Come vengano richiamati, o se non lo siano (per esempio nomi composti o presi dai dati).
- [Da chiarire] Valori restituiti, condizioni e ordine di chiamata degli eventi.

## Oro dell'eroe (dettagli in `analysis/hero_gold.md`)
[Verificato] L'oro è l'intero a `cHero+0x80`. Non c'è un unico punto di scrittura: la sequenza di somma
è ripetuta in linea in più funzioni.

| Percorso | Funzione | Verifica in PCSX2 |
|---|---|---|
| Acquisto | `0x0014bb80` | valore |
| Vendita | `0x0014be30` | valore e prezzo mostrato |
| Gemme sul tabellone | `0x001acd38` | scrittura |
| Fine battaglia (due somme) | `cVictoryMenu::vf19` `0x00159ca0` | scrittura |
| Ricompensa di missione | `QUEST_REWARD_GOLD` → `0x0013fec8` | valore e ricompensa mostrata |
| Tasse di una città | `0x0016bc20` | scrittura e limite 99999 |
| Script | `ADD_GOLD`, `SUBTRACT_GOLD`, `QUEST_SPEND_GOLD` | non verificati |

## Programma nativo (`port/`)
`Graphics` (immagini e caratteri dai dati estratti, con SDL3), `HeroPanel` (intestazione e scheda dell'eroe), `Battle` (battaglia sopra `BattleLoop`), `Campaign` (mappa e missioni), `Lists`, `Audio` e `main.cpp` (finestra, comandi, pila dei menu). Dipende
da `decomp/`, che resta senza dipendenze di piattaforma.

## Moduli ricostruiti in `decomp/`
| Area | Moduli | Evidenze |
|---|---|---|
| Battaglia e tabellone | `cGridManager`, `BattleLoop`, `TurnOrder`, `Spells`, `StatusEffects`, `MonsterAI`, `cGemMovement` | `analysis/board.md`, `spells.md`, `ai.md`, `animations.md` |
| Eroe e progressione | `cHero`, `HeroProgress`, `HeroSave`, `cHiScoreTable` | `analysis/progression.md`, `FORMATS.md` |
| Mappa, città, missioni | `WorldMap`, `CityMenu`, `Shop`, `Quests`, `QuestWorld`, `QuestHost`, `Citadel`, `cConversation` | `analysis/map.md`, `shop.md`, `citadel.md`, `conversations.md` |
| Minigiochi | `ForgePuzzle`, `SpellStudy`, `CapturePuzzle`, `RuneKeeper`, `RuneTable` | `analysis/capture.md`, `runes.md` |
| Presentazione | `cMenu`, `cSprite`, `cSpecialEffect`, `cParticleSystem`, `cMusicManager`, `cCutScene`, `cOptionsManager` | `analysis/menus.md`, `animations.md`, `audio.md` |
| Schermate | `menus/` (`cSageMenu`, `cMenuStack` e una classe per schermata) | `analysis/screens.md` |
| Dati | `BinaryXml`, `GameData`, `TextLibrary`, `ScriptHost` | `FORMATS.md`, `LUA_API.md` |

Nessun modulo disegna o produce audio: danno rettangoli, testi, eventi e guadagni a chi li usa.
