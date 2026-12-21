# Cattura dei mostri

Codice: `decomp/CapturePuzzle`, `SaveHero::CanCapture`/`AddCaptured` (`decomp/HeroSave`). Prova: `build/play_capture`.

## Quando si può — [Letta] `0x00189f30`
- La Segreta è costruita (`+0x190`, primo dei 9 indicatori degli edifici della cittadella).
- Almeno **3 vittorie** contro quel mostro (`+0x100`, vittorie > 2). Il testo del gioco dice «più di 3»: non è ciò che
  fa il codice.
- Il mostro non è un boss (`Data/boss`, `+0x24a`) né di tipo `City`.
- Non è già prigioniero (`+0x120`) né cavalcatura (`+0x130`).

Il pulsante «Cattura» è in `cMonsterInfoMenu` (`0x00139740`, voce 2), che prepara la prova con `0x00169040`.

## La prova (modalità 2 della battaglia, `+0x1c`)
- [Letta] `0x00169040`: tabellone dal blocco `Capture` del file del mostro (`+0x148`), righe 1-8; coda delle gemme in
  arrivo azzerata (`0x001a8ce8`); indicatori `+0x384`..`+0x38b` spenti. Quindi niente gemme nuove, jolly, turni extra,
  linee da 4 e 5, penalità per scambi senza linee, mosse del mostro (`+0x388`).
- [Letta] `0x001ab608`: la prova finisce quando non restano mosse (in battaglia normale si rifarebbe il tabellone).
- [Letta] `0x001a9a38`, `0x00184350`: riuscita solo se tutte le celle sono vuote; altrimenti si può riprovare.
- [Letta] `0x00102a68`: riuscendo, il mostro con `Data/mount` (`+0x249`) entra fra le cavalcature (`0x0018c768`), gli
  altri fra i prigionieri (`0x0018c4d8`, valore 1).

## Verifica
- Con queste regole tutte le 60 griglie dei file dei mostri hanno una soluzione (`play_capture --all`, ricerca
  esaustiva con taglio delle posizioni perse).
- [Verificato] In gioco (2026-12-07) la soluzione calcolata per lo Scorpione (7 scambi) svuota il tabellone e cattura
  il mostro.
- [Pianificato] Confronto dell'elenco dei catturabili con quello calcolato dal salvataggio (`MKNI MWIG MSCO MWYV MGSH
  MGWA MOLO MSWO MDSP`).
- [Verificato] Lo Scorpione appena catturato compare nella Stalla al livello 1.

## Da chiarire
- Gli altri 8 edifici di `+0x190` e l'apprendimento degli incantesimi dai prigionieri (Torre del Mago).
