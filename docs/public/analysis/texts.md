# Testi localizzati

Codice: `decomp/TextLibrary.{hpp,cpp}`, `decomp/BinaryXml.{hpp,cpp}` (formato in `../FORMATS.md`).

## Funzioni
| Indirizzo | Ruolo |
|---|---|
| `0x0021b470` / `0x0021b288` | oggetto dei testi (`*0x002f6f98`): `std::map` chiave -> testo a `+4`, voci a `+8` |
| `0x0021b4c8` | carica un file |
| `0x0021bc48` | toglie un file e le sue chiavi |
| `0x0021bba0` | cerca una chiave |
| `0x0021c3e0` | nome della cartella della lingua (`English`, `French`, `German`, `Italian`, `Spanish`) |
| `0x001c07b8` | `GET_TEXT` |
| `0x001c08c8` | `GET_TEXT_FORMAT_INT` |

- [Letto] Un file è caricato una sola volta; un percorso senza `\` è preceduto dalla cartella della lingua. Si leggono
  gli elementi `Text` di `TextLibrary`: attributo `tag` = chiave, contenuto = testo. Con chiavi ripetute vale la prima
  inserita. Il confronto è esatto, maiuscole comprese (`0x0027d488`).
- [Letto] `GET_TEXT` restituisce il testo, o la chiave se manca; `GET_TEXT_FORMAT_INT` usa il risultato come formato di
  `printf` con l'intero (troncato). Le stringhe passano a Lua in UTF-8 (`0x002ac990`, `0x002ac470`).
- Differenza del nostro codice: `FormatInt` espande solo `%d`, `%i` e `%%`.

## Verifica
- [Verificato in gioco, 2026-12-07] `tools/pcsx2_check_texts.py`: dizionario letto dalla memoria durante una battaglia,
  2712 voci da 19 file italiani (`GameText`, `PlatformText`, `ps2`, `PQ_EFIGS`, `TutorialsText`, i file `Standard*Text`,
  `RunesText` e il testo della missione in corso): 0 valori diversi, 0 voci senza file.
- [Verificato] `build/check_texts.exe LINGUA`: circa 10500 chiavi per lingua; delle 1274 chiavi scritte per esteso negli
  script ne manca una, `[QUEST_Q2I4_MESSAGE]`, assente anche da `Q2I4_Text.xml`.
- [Da chiarire] Quando il gioco carica e scarica i singoli file (missioni, conversazioni, scene).
