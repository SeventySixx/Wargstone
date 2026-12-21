# Dialoghi (`Assets/Conversations`)

Moduli: `decomp/cConversation.hpp` / `.cpp`, test `tests/test_conversation.cpp` (273 dialoghi, 1616 battute per eroe,
233 chiamate agli script).

## File `[Letto]` 0x001d8010, 0x001d8898
`<Conversation>`: `Description`, `Text file="English\..."` (il prefisso `English\` viene sostituito con la lingua),
`Backdrop`, due `Character` (`type` `player` o `npc`; per gli npc `portrait`, `portraitindex`, `name`), `Actions`.

| `Action type` | Effetto |
|---|---|
| `talk`, `talk_male`, `talk_female`, `talk_young`, `talk_old`, `talk_youngmale`, `talk_oldmale`, `talk_youngfemale`, `talk_oldfemale` | battuta del personaggio `character`, solo se sesso ed età dell'eroe corrispondono |
| `wait` | attende il tasto |
| `scriptcall` | chiama `object.function` (Lua) e prosegue |
| `end` | chiude |

Sesso ed età vengono dal ritratto scelto (`Professions/*.xml`, attributi `sex` e `age`; `0` = maschio, `0` = giovane),
indicizzato dalla variante salvata (`0x00193c30`, `0x00193c80`). `[Verificato sui dati]` per le quattro combinazioni ogni
dialogo dà lo stesso numero di battute.

## Finestra (`cConversationMenu`) `[Letto]` 0x0010a3c0, 0x0010a7d0, 0x0010a060
Fasi: apertura 400 ms; entrata del fumetto a ogni battuta 200 ms (trasparenza da 50 a 255, sale di 50 punti);
scrittura, una lettera ogni 25 ms, pagine di 4 righe; attesa del tasto. Il tasto durante la scrittura completa la pagina;
l'evento 10 salta tutto il dialogo eseguendo comunque le azioni restanti (chiamate agli script comprese).
Il modulo dà la sequenza delle azioni e i tempi; non disegna e non è stato confrontato azione per azione col gioco.

Porting (2026-12-18): scrittura lettera per lettera e pagine di 4 righe in `cConversationMenu`. `[Letto]` 0x0010a060
(tasto), 0x0010a7d0 (stato 2), 0x0010b038 (pagina seguente), 0x0010b098 (riga seguente), 0x0010b0c8 (disegno: righe
larghe 450 a +20,+10, a capo alla stessa larghezza in 0x0010acd8; freccia `SpeechBubble.png` (496,0) 16×8 in +450,+93, accesa 24 fotogrammi su 40). `[Verificato]`
sul dialogo di «2º ingranaggio» a Silvermyr: stesse righe e stessa divisione in due pagine. `[Ipotesi]` il gioco, che avanza al massimo di una lettera a fotogramma, scrive forse un po' più
lentamente dei 25 ms usati qui. Apertura (`[Letto]` 0x0010a404): in 400 ms lo sfondo va da 32×16, centrato 38 punti sopra il luogo del dialogo, alla
fascia 1024×512; ritratti, fumetto e nome del luogo compaiono dopo. Entrata del fumetto a ogni battuta (0x0010a5dc):
200 ms, sale di 50 punti, opacità da 50 a 255, x 145 o 396. `[Ipotesi]` il luogo di partenza è quello sullo schermo
della mappa; non confrontate in movimento col gioco.

Ritratti grandi (`[Letto]` 0x0010b0c8, 0x0010a5dc): se l'immagine è più larga di 256 (14 ritratti su 36 sono 512×512)
il ritratto occupa 512×512 dalla cima della fascia, e quando parla il fumetto sta a (345, 148) a sinistra o (196, 148)
a destra. Non confrontati a schermo col gioco.
