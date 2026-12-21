# La Cittadella

Modulo: `decomp/Citadel.hpp` / `.cpp`, test `tests/test_citadel.cpp`. Edifici costruiti: 9 byte a `cHero+0x190`.

## Edifici `[Letto]` tabella a `0x002c01b0` (32 byte per voce: richiesto, prezzo, testi, icone)

| n | Edificio | Prezzo | Richiede | Cosa dà (testo di aiuto del gioco) |
|---|---|---|---|---|
| 0 | Segreta | 250 | | cattura dei nemici e cavalcature |
| 1 | Torre dei maghi | 400 | 0 | incantesimi dai prigionieri |
| 2 | Stalla | 500 | 0 | addestramento delle cavalcature |
| 3 | Forgia | 600 | | creazione di oggetti; dà le rune `UDAG`, `UCRA`, `UFIR` |
| 4 | Officina d'assedio | 800 | 3 | assedio delle città |
| 5 | Tempio | 1000 | | abilità in cambio di oro |
| 6 | Torri | 1250 | | ribellioni dimezzate (`0x0018de18`) |
| 7 | Forziere | 1500 | | rendita delle città +50% (`0x0018de18`) |
| 8 | Statue | 2500 | | titolo di re o regina, morale +5 |

## Costruzione `[Letto]` `0x001059c0`, `0x001067d0`, `0x00107520`
Il pulsante è attivo se l'edificio richiesto c'è e l'oro basta; il prezzo si toglie dall'oro. Le Statue, dopo il
messaggio, aggiungono il premio `AKNG` (il suo script dà il morale) e rinominano l'eroe con `[KING_X]` o `[KING_Xa]`.
La forgia rifiuta di creare oltre 250 oggetti (codici che iniziano per `J`).

`[Verificato in gioco]` solo la costruzione della Segreta (prezzo 250, `ui.md`).
