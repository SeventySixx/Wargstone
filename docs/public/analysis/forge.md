# La forgia: creare oggetti runici

Codice: `decomp/ForgePuzzle`, `RuneTable::Craft`, `SaveHero::AddItem`. Prova: `build/play_forge BASE MODIFICA POTENZA`,
`build/play_forge --list` (combinazioni delle rune dell'eroe salvato).

## Ricetta — [Letta] `0x00146830`, `0x001476a0`
- Le rune dell'eroe sono nel salvataggio (`+0x170`). Se ne scelgono tre: base, modifica, potenza.
- Oggetto: `J` seguito dai caratteri `code` delle tre rune (`Assets/Runes/Runes.xml`).
- Difficoltà: somma dei `diff_add` per il prodotto dei `diff_mult`, arrotondata. I due campi sono
  `+0x1c` e `+0x20` del record.
- Martelli da distruggere: `(difficoltà - 100) / 55`, fra 1 e 21 (`0x0012c790`).

## Preparazione (modalità 5) — [Letta] `0x0016a640`
- Tabellone iniziale normale con tre martelli (gemma 17): colonne 1-3, 6-8 e 4-5.
- Fra le gemme in arrivo i martelli prendono il posto dei jolly (3 su 102).
- Nessun turno extra, jolly, premio o penalità.

## Regole — [Letta] `0x001ac2d8`, `0x0012d2d8`, `0x0012d440`, `0x0012e830`
- Ogni martello distrutto (linea, esplosione, linea lunga) vale un punto.
- Se dopo il punto l'obiettivo non è raggiunto, **tutto il tabellone si svuota** e ne scende uno nuovo.
- Linea da 4: distrugge la riga o la colonna; se ci sono n martelli, n - 1 punti si sommano subito (il primo distrutto
  svuota tutto).
- Linea da 5: come sopra, poi distrugge tutte le gemme del suo tipo.
- Quinta cascata di fila: compare un martello (`0x001ab6d8`, `0x0012d1a8`).
- Fallimento se non restano mosse (`0x001a9e78`).
- Riuscita: l'oggetto entra nell'inventario se non c'è già (`0x0012ce58`, `0x0018b518`). Nel codice letto le rune non si
  consumano ([Da chiarire] in gioco).

## Verifica
- Giocatore automatico (conosce le gemme in arrivo): gli oggetti provati si possono creare.
- [Verificato] In gioco (2026-12-07) con `UCRN UDWA UPOI`: 7 punti richiesti, e distruggendo un martello il tabellone
  si svuota.
