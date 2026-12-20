# Codice decompilato (decompilazione funzionale)

## Convenzioni
- C++ moderno; un file per classe; i nomi delle classi sono quelli originali (RTTI).
- Identificatori e commenti in inglese.
- Ogni funzione ricostruita riporta l'indirizzo di origine e uno stato:
  - `[Ipotesi]` ricostruzione non ancora controllata sul disassemblato;
  - `[Letta]` confrontata con il disassemblato;
  - `[Verificata]` confrontata con il gioco in esecuzione (PCSX2).
- I nomi di metodi e campi sono ricostruiti, salvo indicazione contraria, e motivati nel commento.
- Nessuna dipendenza dalla PS2 nella logica di gioco; nessun codice di porting.
- Ogni comportamento ricostruito ha un test automatico in `tests/`.
- È codice riscritto: non si copiano nel repository listati del decompilatore, script o dati del gioco.

## Verifica in PCSX2
Quali funzioni provare: verifica a campione (`docs/TECHNICAL_NOTES.md`, sezione 1).
Si osservano i valori in memoria prima e dopo un'azione e si confrontano con il codice ricostruito.
Procedura in `docs/TECHNICAL_NOTES.md` (PCSX2 con DebugServer): watchpoint in scrittura, istruzione, valori e
chiamanti. Il valore mostrato a schermo lo annota chi gioca; senza, risulta verificata solo la scrittura.
