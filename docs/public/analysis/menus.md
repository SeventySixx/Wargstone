# Menu (`Assets/Screens/ps2`)

Moduli: `decomp/cMenu.hpp` / `.cpp`, test `tests/test_menu.cpp` (61 file, 5600 widget). Il disegno di ogni classe è
descritto in `ui.md`; qui la lettura dei file e il modulo portabile.

- I file in `Assets/Screens/` sono vuoti: il contenuto è in `Assets/Screens/ps2/` (le varianti `_Wide` sono il 16:9).
- `<Menu x y width height modal gp_entry>`; `<Assets>` dà le grafiche per stato (`Button`, `Drop`, `Scroll`, `Sound`);
  poi i widget: `Icon`, `String`, `Button`, `TextButton`, `DoubleTextButton`, `Checkbox`, `Droplist`,
  `GamepadDroplist`, `Editor`, `VScrollbar`, `Listbox`, `GamepadButton`, `Pad`.
- `[Verificato]` i figli sono disegnati nell'ordine inverso del file (l'ultimo del file sta sotto).
- Opzioni del testo di `String` `[Letto]` 0x00214210: 0x800 se `multiline` non è `on`; `justify` `left` 1, `center` 4,
  `right` 2; `vjustify` `top` 8, `center` 0x10, `bottom` 0x20. `[Verificato]` i pulsanti con testo hanno 0x14, quelli del
  pad 0x11. `[Ipotesi]` le caselle di spunta 0x11.
- Spostamento col pad: `gp_up/down/left/right` (`null` = niente). `[Ipotesi]` i widget nascosti o spenti si saltano.

## Verifica contro il gioco
`py -3.11 tools/check_menu.py NomeMenu` confronta nome, rettangolo e opzioni del testo di ogni widget con le finestre
in memoria. `[Verificato]` il 2026-12-12: `SinglePlayerMenu` 76, `MainMenu` 4, `OptionsMenu` 127, `HeadToHeadMenu` 76,
tutti uguali.

## Non compreso nel modulo
La logica dei singoli menu (testi dinamici, visibilità, azioni), le grafiche disegnate dal programma (`UserGraphic`),
la barra di scorrimento, le liste, l'elenco aperto delle tendine e il cursore dei campi di testo.
