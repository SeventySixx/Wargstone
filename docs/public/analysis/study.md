# Studio degli incantesimi dai prigionieri

Codice: `decomp/SpellStudy`, `SaveHero::Studiable`/`Learn` (`decomp/HeroSave`). Prova: `build/play_study CODICE`.

## Quali incantesimi
- Quelli con `learn="1"` nei file dei mostri prigionieri (`+0x120`) che l'eroe non ha già (`cSelectSpellMenu`,
  `0x001482c0`; il filtro è letto solo in parte). Serve la Torre del Mago ([Da chiarire] quale indicatore di `+0x190`).

## Preparazione (modalità 6 della battaglia) — [Letta] `0x0016a060`
- Solo l'eroe, con il bonus della cavalcatura; tabellone iniziale e gemme in arrivo normali.
- Indicatori: accesi gemme nuove, jolly, moltiplicatori e linee lunghe; spenti turni extra, mosse dell'avversario e
  penalità per gli scambi senza linee.

## Obiettivi — [Letta] `0x00152bf8`, `0x00152a00`
Cinque: terra, fuoco, aria, acqua, pergamene. Con `s` = `Learn/score` dell'incantesimo:
- pergamene = `(s - 100) / 50`;
- `base = s / 7 + 4 x costo massimo + somma dei costi`, all'elemento più costoso; poi `base x 3/4`, `base / 2`,
  `base / 4` agli altri in ordine di costo (a parità: terra, fuoco, aria, acqua);
- ogni obiettivo vale almeno 3.

## Regole — [Letta] `0x001ac2d8`, `0x001acd38`, `0x00154a98`
- Il mana di una linea conta col bonus dell'abilità, come in battaglia; teschi, oro e stelle non contano.
- Linea da 4: lascia una **pergamena** (gemma 16) nella terza cella e vale il doppio; da 5: pergamene nella seconda e
  quarta cella, vale il triplo.
- Alla quinta cascata di fila spariscono teschi, stelle, oro e teschi rossi (`0x001ab6d8`, `0x00153708`).
- I teschi rossi esplodono; le gemme colpite contano una a una, senza bonus.
- Raggiunto un obiettivo, tutte le gemme di quel tipo spariscono dal tabellone.
- Riuscita con tutti e cinque completi; fallimento se non restano mosse (`0x001a9e78`).
- [Letta] `0x00153398`: l'incantesimo entra nell'elenco `+0xd0` sbloccato, con origine 2, e negli slot se ce ne sono
  meno di 6. Con origine diversa da 0 **costa la metà in più** (`0x001a0948`).

## Verifica
- Giocatore automatico (conosce le gemme in arrivo, quindi non misura la difficoltà): i sei incantesimi studiabili
  dell'eroe salvato risultano ottenibili.
- [Verificato] In gioco (2026-12-07): gli obiettivi mostrati per Furia (`SENR`) coincidono con quelli calcolati, e lo
  studio riuscito la fa apprendere.
- [Pianificato] Costo in battaglia di un incantesimo studiato (previsto: Furia 3 terra, 9 fuoco).
