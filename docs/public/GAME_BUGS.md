# Difetti del gioco originale

Errori di programmazione presenti nel gioco, da approfondire e sistemare più avanti (richiesta dell'utente,
2026-12-07). La decompilazione li riproduce com'erano: le correzioni andranno decise a parte, perché cambiano il
comportamento rispetto all'originale.

Qui vanno solo i difetti del gioco, non quelli del nostro codice.

| Dove | Difetto | Effetto probabile | Correzione possibile | Stato |
|---|---|---|---|---|
| `Assets/Spells/SKLO.lua`, `CastSpell` | `GET_GEM(gridx, gridy)` con due variabili mai definite | nessuno visibile: il risultato (`typ`) non è usato | togliere la riga | [Letto] |
| `Assets/Spells/SDDI.lua`, `CastSpell` | `Std_EnemySpellEffect(idxEnemy, ...)` con `idxEnemy` mai definita | l'animazione sul nemico non compare; il danno è inflitto regolarmente | passare `idxCaster`, come negli altri incantesimi | [Letto] |
| `0x0019fda8`, disponibilità delle missioni | il divieto `notaward` confronta i premi dell'eroe con il valore di `award` (verificato sulle istruzioni, `0x001a0318`) | latente: nessuna missione usa `notaward` | confrontare con `notaward` | [Letto] |
| `0x00193530`, accettazione di una missione | la percentuale iniziale è scritta nella voce successiva a quella appena aggiunta | di norma nessuno (vale 0); con 4 missioni scrive oltre l'elenco | usare l'indice della voce aggiunta | [Letto] |
| Missioni `Q1Q0`, `Q2G1`, `QP01`, `OnCompleteAction` | `QUEST_MESSAGE(..., myLocation)` con `myLocation` mai definita | il messaggio dopo lo scontro non compare (`0x001caf00` vuole tre testi) | passare `idLocation` | [Letto] |
| `Q3W2.lua` e `QU02.lua`, `CallbackConvB` | `QUEST_MESSAGE` con `myTitle` (Q3W2) o `idLocation` (QU02) mai definite | il messaggio non compare | definire la variabile | [Letto] |
| `Q3I3.lua` (due volte) e `Q3W2.lua` | `QUEST_COMPLETE_PART` con due argomenti invece di tre | nessuno: il gioco ignora la chiamata. In `Q3I3`, se funzionasse, farebbe avanzare la missione senza combattere | togliere le chiamate | [Letto] |
| `Q3W2.lua` | `tirianin` mai definita nelle due `Std_AddEncounter` | l'incontro è aggiunto comunque; la rimozione di quello precedente sulla stessa strada non avviene | definire il luogo | [Letto] |
| `Q0S4.lua`, `OnEnterLocation` | confronta con `myDestination`, mai definita | il messaggio all'arrivo non compare mai | definire il luogo | [Letto] |
| `Q0Q2.lua`, `OnBegin` | `QUEST_ADD_RUIN(myLocation)` con `myLocation` mai definita | nessuno visibile: la missione non usa rovine | togliere la riga | [Letto] |
| `Q0I4.lua` e `Q0Q7.lua` | controllano `encounterId` / `encounterId1` al posto della variabile appena letta | nessuno visibile: rimuovere o aggiungere un incontro due volte non ha effetto | usare la variabile giusta | [Letto] |
| `Q0Q0.lua`, `OnQueryProgress` | due rami con la stessa condizione (`lostToThief == 0`) | dopo la sconfitta contro il ladro il testo di avanzamento resta vuoto | `lostToThief == 1` nel secondo | [Letto] |
| `Assets/Items/IGPK.lua`, `OnReceiveXP` | restituisce 0 anche a battaglia finita, quando non può più dare abilità temporanee | indossando il Branco di Gnoll si perde l'esperienza di premi e missioni ([Da chiarire] se voluto) | restituire `value` a battaglia finita | [Letto] |
| `0x0014e620` e `0x0014be30`, vendita | un oggetto runico non è nella tabella degli oggetti (indice -1): alla vendita il codice da togliere è letto fuori tabella | [Ipotesi] si incassa 1 moneta e l'oggetto resta, ripetibile | togliere l'oggetto per codice | [Letto] |

## Perché il gioco non si blocca
[Letto] `GET_GEM` (`0x001bf008`) e `GET_ENEMY` (`0x001beee8`), se un argomento non è un numero, scrivono un messaggio
nel registro, non restituiscono valori e lo script continua. I nomi delle variabili compaiono anche nel bytecode
originale, quindi non sono un effetto della decompilazione degli script.

## Da fare
- [Pianificato] Verificare in gioco i due effetti (lanciare `SKLO` e `SDDI`).
- [Letto] Negli script delle missioni la ricerca delle variabili mai definite è fatta (2026-12-08): i casi sono nella
  tabella e i nomi risultano come globali nel bytecode originale.
- [Pianificato] Cercare in modo sistematico altre variabili usate e mai definite negli altri script: la prova attuale
  (`build/check_scripts.exe`) trova solo i difetti che producono un errore nel percorso eseguito.
