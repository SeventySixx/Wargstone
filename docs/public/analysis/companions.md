# Compagni

Codice: `decomp/QuestWorld` (gestione), `decomp/BattleSetup` (in battaglia). Dati: `Assets/Companions/*.xml` e `.lua`.

## Voce nel salvataggio (`+0x160`, 8 byte) — [Letto]
Codice, conteggio a 16 bit (byte 4), «nel gruppo» (byte 6).
- Ingresso (`0x0018d1c0`, da `QUEST_ADD_COMPANION`): se ci sono meno di 8 compagni nel gruppo, conteggio 1 e byte 6 a 1;
  altrimenti entrambi 0. Un compagno già presente non cambia.
- `QUEST_REMOVE_COMPANION` (`0x0018d498`) toglie la voce.
- Solo chi ha il byte 6 agisce in battaglia (`cHero::vf09`, `0x00193a98`: gancio `OnStartBattle`).

## Congedo e ritorno (scheda dei compagni, `cHeroDetailsMenu`, `0x001207c8`) — [Letto]
- Nel gruppo: si può congedare (`cDepartureMenu`, `0x0010ef90`): byte 6 a 0 e conteggio +1. Se l'XML ha `uses` maggiore
  di 0 e il conteggio lo raggiunge, la voce è tolta; in tutti i dieci compagni `uses` è 0, quindi non succede mai.
- Lasciato: aspetta nel luogo `home` dell'XML. Si riprende dalla stessa scheda solo se l'eroe è lì (`+0x1b8`) e il
  gruppo ha meno di 8 membri (`cCompanionMenu::vf11`, `0x00109188`): torna il byte 6.

| Compagno | Casa | Compagno | Casa |
|---|---|---|---|
| `NDKH` | `CGAL` | `NPAT` | `CHYA` |
| `NDRO` | `WDRT` | `NSER` | `CBAR` |
| `NELI` | `CYLA` | `NSUN`, `NSUS` | `CHTP` |
| `NFLI` | `CDRH` | `NWIN` | `WTIR` |
| `NKHA` | `WHPS` | | |

## Verifica
- Prove in `tests/test_hero_save.cpp`.
- [Verificato] In gioco (2026-12-08), a Bartonia (casa di `NSER`), letto in memoria: Serephine congedata e ripresa ha
  conteggio 2 ed è nel gruppo; Khalkus (`NKHA`), lasciato, ha conteggio 2 ed è fuori dal gruppo; Syrus, non toccato,
  resta a 1. Come nel nostro codice.
