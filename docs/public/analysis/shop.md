# Negozio (`decomp/Shop`, `cShopMenu`)

Tutto [Letto] salvo dove indicato.

## La merce — `0x0014cb28`, `0x0014d230`
- Non dipende dalla città: è estratta con un `cDice` seminato con
  `iniziale del nome | battaglie << 8 | vittorie << 16` (nome `+4`, battaglie `+0x1ae`, vittorie `+0x1b0`).
  Cambia quindi dopo ogni battaglia ed è prevedibile.
- Urna: ogni oggetto compare tante volte quanto la sua rarità (`<Shop rarity>`); si estraggono fino a 20 oggetti
  diversi in al più 1000 tentativi. Quelli già posseduti sono tolti dopo, senza sostituzione.
- Prezzo: `<Shop cost>`. Si può comprare se l'oro basta e il requisito (livello o abilità, `0x0018bed0`) è soddisfatto.
- Ordine: per posizione (testa, corpo, arma, varie), ciascuna con la sua intestazione, poi per prezzo (`0x00149e58`,
  ordinamento introsort della STL SGI, riprodotto per le righe equivalenti).
- Tabella degli oggetti in memoria (voci di `0x28` byte): ordinata per posizione, costo e codice. [Verificato] il
  2026-12-08 su PCSX2: 160 voci, costo, rarità e posizione uguali ai file.
- [Da chiarire] Gli elementi `<Item>` e `<Spell>` dei file delle città non sono usati da `cShopMenu`.

- [Verificato] In gioco (2026-12-08): con 175 battaglie e 131 vittorie l'elenco del negozio coincide con quello previsto,
  confermato dall'utente. L'identità fra città diverse non è stata controllata in gioco.

## Rune in vendita — `0x0014dc48` (non ricostruite)
Con la Forgia (edificio 3 della cittadella, `+0x193`), il negozio offre anche 2d3-2 rune fra quelle conosciute dagli **altri**
eroi caricati e non possedute, a 50 volte il loro valore. Con un solo eroe non compare nulla.

## Vendita — `0x0014e620`, `0x0014be30`
Oggetti non indossati con costo maggiore di zero, a un quarto del prezzo (troncato). Gli oggetti runici hanno costo 4
(`0x00199628`), quindi si vendono a 1; vedi `docs/GAME_BUGS.md`.

## Ingresso nell'inventario — `0x0018b518`
Vale per acquisti e premi delle missioni: l'oggetto entra una volta sola, **già indossato** se in quella posizione non
se ne indossa un altro e l'eroe soddisfa il requisito. Dopo l'acquisto di un oggetto non indossato il gioco chiede se
equipaggiarlo (non ricostruito). [Pianificato] Applicare la regola anche agli oggetti runici della forgia.

## Strumento
`build/play_shop.exe [BATTAGLIE VITTORIE]` (dalla radice) mostra merce e vendite dell'eroe salvato.
