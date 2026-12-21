# Animazioni

## Figure animate (`Assets/Sprites`, classe cSprite)

Moduli: `decomp/cSprite.hpp` / `.cpp`, test `tests/test_sprites.cpp` (legge tutti i 57 file: 158 animazioni).

### Formato `[Letto]` 0x001dc6e8
`<Sprite id file hero monster name>`: `id` sono quattro caratteri (chiave del registro), `file` l'immagine. Dentro,
un `<Animation type directions [flipxy]>` per animazione: `walk` (0), `stand` (1), `wait` (2), `effect1` (3),
`effect2` (4), `icon` (5), `ride` (6); `<Position x y width height spacex spacey originx originy>` e una lista di
`<Frame index duration offx offy [scale]>` (durate in millisecondi). `directions` nei file vale 1 oppure 8;
nessun file usa `flipxy`.

### Disegno `[Letto]` 0x001dc108, 0x001dbbf8
- Direzione: angolo in gradi (troncato, riportato in 0–359), poi `(g+22)/45 % 8` (8 direzioni), `(g+45)/90 % 4`,
  `(g+90)/180 % 2`.
- Fotogramma: il primo la cui durata cumulata raggiunge `tempo % durata totale`, estremo compreso.
- Ritaglio: colonna = direzione, riga = `index` (scambiati con `flipxy`), passo `spacex`/`spacey`.
- Posizione: punto della figura + (`offx`, `offy`) − (`originx`, `originy`); con `scale` la figura cresce attorno al
  centro (incrementi troncati verso zero).
- Il tempo si accumula dalla creazione a ogni disegno; cambiare animazione non lo azzera (0x001dbb28, 0x001dbbc0).

### Chi le usa `[Letto]`
Solo la mappa del mondo:
- eroe (0x001da518, 0x001da890): figura scelta dalla classe e dall'aspetto del personaggio; animazione `walk`, sempre
  in esecuzione; con una cavalcatura (figura indicata dall'oggetto, +0x24c) la cavalcatura usa `walk` e l'eroe
  `ride`; angolo iniziale π;
- incontri (0x001da2b0): animazione `wait` (il mostro che pulsa), angolo π.

Nessun chiamante imposta `stand`, `effect1`, `effect2` o `icon` (0x001dbbc0 riceve solo 0, 2 e 6).
`[Da chiarire]` se `CombatExplosion` sia mai creata.

## Effetti speciali (`Assets/Effects`, cSpecialEffectManager)

Moduli: `decomp/cSpecialEffect.hpp` / `.cpp`, test `tests/test_effects.cpp` (48 effetti fino alla fine: 8360
rettangoli, 22 emettitori avviati e fermati).

- Caricamento `[Letto]` 0x001b1690 / 0x001b03a0: tutti i `.xml` della cartella; 13 parametri (0x001b0140), alfa e
  colori scritti in 0..1 e tenuti in 0..255; `type` vale sempre `oneshot` nei file.
- Valore di un parametro `[Letto]` 0x001b0e70 (interi, troncati) e 0x001b0f18 (`rotation`): parte da `Initialize`;
  ogni `Animate` è raggiunto a `time` secondi, con `linear` interpolando dal punto precedente, con `discrete` di scatto.
- Istanze `[Letto]` 0x001b1cd8 (avvio, primo posto libero), 0x001b2510 (avanzamento e disegno), 0x001b23f8 (arresto).
- Figli `[Letto]` 0x001b2510: partono a `time` e finiscono a `time + duration` (la durata scritta nel figlio). Nascono
  nel punto del padre (origine più `dest_x`/`dest_y` di quell'istante) più (`x`, `y`); poi, se non sono `global`,
  seguono il punto del padre **senza** lo scostamento. Di un figlio di tipo effetto si disegna solo il rettangolo: i
  suoi figli non partono.
- `tools/effects.py` applica le stesse regole (senza il movimento dei figli nel tempo, e non ancora confrontato con il
  gioco a questo proposito).

## Particelle (`Assets/Particles`, cParticleSystem)

Moduli: `decomp/cParticleSystem.hpp` / `.cpp`, test `tests/test_particles.cpp` (51 definizioni). Formato e
simulazione erano già descritti in `ui.md` (sezione Particelle); il modulo li riscrive in C++ e aggiunge:

- `[Letto]` 0x0020d510 / 0x0020c9a0: allo scadere di `lifetime` l'emettitore è segnato (+0xc4): non è più aggiornato
  né disegnato, quindi le sue particelle spariscono subito; la pulizia della lista avviene ogni secondo (0x0020d868).
- `[Letto]` 0x0020dfa8: spostare un emettitore non riaggiunge lo scostamento `Position` del file.
- `[Letto]` 0x0020d738: il vento (solo per `wind on`: `LargeSmoke`, `SmallSmoke`) parte da (0,5; 0; 0) e a ogni
  fotogramma, con probabilità dello 0,8%, va in 40 fotogrammi verso una x casuale. `[Verificato]` in memoria
  (0x0032dd9c = 0,99; limiti a +0x18..+0x34 del sistema: x fra 0 e 1, y e z 0).
- Il generatore di numeri casuali è passato dall'esterno: la sequenza del gioco non è riprodotta.

## Scene illustrate (`Assets/CutScenes`, cCutScene)

Moduli: `decomp/cCutScene.hpp` / `.cpp`, test `tests/test_cutscene.cpp` (le sei scene della storia).

- File `[Letto]` 0x001e1a10: `SlideShow` (area, `duration`), `Bitmap`, `Clear`, `Image` (ritaglio), `Display` con
  `Key parameter value time`; parametri `x`, `y`, `angle` (gradi), `scale`, `alpha` (0x001e2ca8). File dei testi
  `[Letto]` 0x001e0430: `voice`, `voicedelay`, `font`, `textx`, `texty`, righe `Text time`.
- Un `Display` vive per `start <= t < start + duration`; ogni parametro parte dal predefinito (0; 1 per `scale` e
  `alpha`), segue le chiavi e tiene fino alla fine l'ultimo valore scritto. Senza `width`/`height` usa quelle
  dell'immagine. La scala è attorno al centro (0x001e3130). I `Clear` sono disegnati sopra le immagini.
- Testo (0x001e0bf8): riquadro 800×100 centrato in `textx`, cima in `texty`; una riga dura fino alla successiva
  (l'ultima fino a `duration`) e compare in un secondo.
- Voce (0x001e0930, 0x001e0df0): parte dopo `voicedelay` ms; intanto il volume della musica è ridotto a un terzo.
  La scena finisce quando è passata `duration` e nessuna immagine è in mostra; si salta premendo e rilasciando un tasto.

## Movimenti delle gemme (`decomp/cGemMovement`, test `tests/test_gems.cpp`)

`[Letto]` `cGemMovementManager` (RTTI) tiene i movimenti; `0x001a7fb8` li aggiorna tutti e poi toglie i finiti. Il
modello non aspetta l'animazione: il disegno somma lo scostamento alla cella (lato 50 punti).

| Movimento | Regola | Indirizzi |
|---|---|---|
| Caduta | scostamento iniziale `(riga di partenza - arrivo)*50`; accelerazione `(9..12)*100`; il primo aggiornamento non muove; si ferma a 0; se la velocità supera 2 suona `snd_stopgem0..3`, al più uno ogni 50 ms | `0x001a72d8`, `0x001a7498`, `0x001a73b0`, chiamante `0x001aa438` |
| Scambio | 250 punti al secondo per asse; oltre 50 la cella avanza e lo scostamento torna 0; all'arrivo uno dei due scambia le celle del modello | `0x001a7518`, `0x001a7670`, `0x001a9510` |
| Mossa non valida | come lo scambio, inverte a 0,25 s, finisce oltre 0,5 s: arriva nella cella vicina, prosegue di 12 punti e torna | `0x001a7858`, `0x001a78d8` |
| Prosciugamana | righe 1..8; accelerazione `10..18`, velocità iniziale x `-4..4`, y `-2..6` **per fotogramma** (limite 400); finisce sotto l'altezza dello schermo (768, `[Verificato]` in `0x0032e014`) e svuota la cella | `0x001a9e78`, `0x001a7980`, `0x001a7a78`, `0x001a7ae0` |

`[Ipotesi]` alla fine di una caduta la chiamata `0x0022d988(0,25; 0x00341438; 300)` è la vibrazione del pad. Il modulo
non è stato confrontato fotogramma per fotogramma con il gioco.
