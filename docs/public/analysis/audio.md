# Audio

## Formato — [Letto] `0x001f0128`, decodifica verificata con ffmpeg
Le estensioni ingannano: i file di `DATA.PAK` non sono WAV né Ogg. Contengono ADPCM della PS2 (blocchi da 16 byte, 28
campioni), mono.

| File | Contenuto |
|---|---|
| `.wav` (89: effetti, voci, scene nelle cinque lingue) | frequenza `u32` (11025, 22050, 44100), 16/28 `float`, numero di blocchi `u32`, blocchi |
| `.ogg` (25: musica) | solo blocchi, tutti con flag 2; frequenza fissa 44100 Hz (`+0x10 = 0xac44` per i tipi 0 e 1) |

`tools/audio.py` li converte in WAV PCM (`analysis/audio/`); `--check` li confronta con ffmpeg (effetti e voci identici).
[Da chiarire] l'arrotondamento dell'SPU2 (ffmpeg tronca; la documentazione PSX somma 32: scarto inudibile).
[Ipotesi] la musica è mono: nessuna discontinuità ai bordi dei blocchi; non ascoltata da me.

## Registro — `Assets/ps2/Assets.xml`
82 voci `Sound` (`docs/SOUNDS.md`): 69 `interface`, 13 `music`; priorità 6 o 7; dissolvenza 2 s per la musica, 0 per gli
altri. Gli script chiamano `PLAY_SOUND(nome)`.

## Riproduzione — [Letto]
- `cAssetSound`: `vf10` carica (`0x001f0128`), `vf11` suona, `vf12` ferma (con dissolvenza in secondi), `vf13` regola il volume.
- Effetti (`0x001f0710`): 24 voci (la 0 è riservata a un suono che la richiede); lo stesso suono non riparte entro 5 ms;
  memoria dei campioni con scarto del meno usato di recente.
- Musica (`0x001f0b40`): un solo flusso; il brano nuovo aspetta la fine della dissolvenza del precedente.

## Scelta della musica — [Letto] `cMusicManager` (`0x0013a430`, `0x0013a518`, `0x0013a748`, tabella `0x002d9290`)
Moduli: `decomp/cMusicManager.hpp` / `.cpp` (con il registro dei suoni), test `tests/test_music.cpp`.

Gli stati sono anche priorità: una richiesta parte solo se il suo numero non è superiore a quello in corso
(`0x0013a2c0`); a brano finito lo stato torna a «nessuno» e si ricalcola (`0x0013a240`).

| Stato | Brano | Quando (in quest'ordine di controllo) |
|---|---|---|
| 5 | `music_boss` | battaglia contro un avversario guidato dal gioco con `+0x24a` acceso |
| 0 | `music_theme` (file scelto) | finestra di conversazione aperta (`cConversationMenu`, `0x002f8e92`) |
| 7 | `music_map` | mappa (`0x002f962a`) o menu di città (`0x002f8be2`) aperti |
| 6 | `music_intro` | menu principale aperto (`0x002f9552`) |
| 4 | `music_about_to_lose` | in battaglia, l'eroe sotto il 25% di vita e messo non meglio del nemico |
| 3 | `music_about_to_win` | in battaglia, il nemico sotto il 25% e messo peggio dell'eroe |
| 8 | `music_background0..4` | tutti gli altri casi; numero a caso fra 0 e 4 (`0x00208548`) |
| 1, 2 | `music_victory`, `music_defeat` | richiesti dalle schermate di vittoria e sconfitta |

- **Tema di conversazione** (stato 0, `0x0013a8a0`): per i primi due interlocutori si cerca, nel nome del file del
  ritratto, l'`owner` di `Assets/Music/StandardThemes.xml` (senza distinguere le maiuscole); il file è
  `Assets\Music\<tema>.ogg`, altrimenti il predefinito `Theme_Selentia`. (Corregge la lettura precedente, per cui lo
  stato 0 voleva dire «nessun brano».)
- Lo 0x0013a518 calcola anche un istante di ricontrollo (+60 s o +2 s), ma l'unico chiamante passa sempre 0: non ha
  effetto. La musica di «vita bassa» resta perché ha priorità più alta del sottofondo, fino alla fine del brano.

## Eventi e suoni — [Letto] (chiamanti che caricano il nome)

| Evento | Suoni | Funzione |
|---|---|---|
| Premi di una linea in battaglia | `snd_air/earth/fire/water`, `snd_gold`, `snd_xp`, `snd_redskull`, `snd_wildcard`, `snd_extraturn`, `snd_damage` | `0x001ac2d8` (turno extra anche `0x001acd38`) |
| Reazioni a catena e sforzo eroico | `snd_cascade1..6`, `snd_heroiceffort`, `snd_voice_heroiceffort` | `0x001ab6d8` |
| Gemma che atterra | `snd_stopgem0..3` a caso (non più di uno ogni 50 ms, con vibrazione) | `0x001a73b0` |
| Mossa illecita | `snd_illegal`, `snd_damage` | `0x001a8dd8` |
| Nessuna mossa possibile | `snd_manadrain` | `0x001a9e78` |
| Tempo scaduto | `snd_damage`, `snd_forceendturn` (tic: `snd_tick`) | `0x00110060`, `cGameMenu::vf03` |
| Cambio di turno | `snd_newturn`, `snd_enemyturn` | `0x00114000` |
| Incantesimo del mostro / resistito | `snd_aispell`, `snd_resistspell`, `snd_extrainput` | `0x001aa3c8`, `0x0015ee90`, `0x00113a28` |
| Uso di un oggetto, attivazione di un compagno | `snd_useitem`, `snd_activatecompanion` | `0x00114688`, `cCompanionActivationMenu::vf02` |
| Vita quasi a zero | `snd_voice_neardeath` | `0x00186e48` |
| Inizio della battaglia (transizione) | `snd_battle` | `0x001ae330` |
| Vittoria / sconfitta (anche minigiochi) | `snd_victory`, `snd_voice_victory` / `snd_defeat`, `snd_voice_defeat` | `cVictoryMenu::vf19`, `0x00102a68`, `0x0012c9c0`, `0x0012ce58`, `0x0012cfc0`, `0x00152e68`, `0x00153398`, `0x00153520` |
| Studio degli incantesimi | `snd_spellcategory` | `0x00154a98` |
| Conversazione | `snd_questconv`, `snd_questconvclick` | `cConversationMenu::vf19` / `vf04` |
| Messaggio di missione, missione completata | `snd_questmessage`, `snd_voice_questcomplete` | `cQuestMessageMenu::vf19`, `0x00193908` |
| Mappa | `snd_addruin`, `snd_addencounter`, `snd_removeencounter` | `0x001722c8`, `0x00172d38` |
| Giorni che passano | `snd_gold`, `snd_rebellion` | `0x0018de18` |
| Nuovo incantesimo al passaggio di livello | `snd_voice_newspell` | `cLevelUpMenu::vf19` |
| Tempio, acquisti e vendite | `snd_donategold`, `snd_buy` | `cBuyStatsMenu::vf11`, `cCityMenu::vf11`, `cTavernMenu::vf11`, `0x0014bb80`, `0x0014be30`, `0x0016bc20` |
| Pulsanti | `snd_buttup`, `snd_buttdown` | dai file dei menu (55 schermate) e da vari metodi dei menu |
| Incantesimi e oggetti | `snd_spell*`, `snd_howl`, `snd_stun`, `snd_stone`, `snd_misceffect` | `PLAY_SOUND` negli script Lua |

`[Verificato]` (ricerca dei nomi nell'eseguibile, negli script e nei file XML): `snd_taunt`, `snd_victoryquest`,
`snd_travel`, `snd_arrive`, `snd_voice_queststage`, `snd_cutscene` sono registrati ma nessuno li nomina.

## Impostazioni (`cOptionsManager`, `decomp/cOptionsManager.hpp`)
`[Letto]` `0x001775a8`, `0x001776b8`, `cOptionsMenu::vf18` (`0x0013c638`): oggetto da 0x40 byte, musica `+0`, effetti
`+4`, tutorial `+0x10`; vibrazione in `0x00341444`; salvataggio automatico a parte (`0x001ebb60`). I volumi hanno 6
livelli, guadagno `livello/5` (tabelle `0x002c0598`, `0x002c05b0`), di partenza 4; con la musica a 0 si ferma.
`[Verificato]` in gioco: 4, 4, tutorial sì, vibrazione no, come mostrato a schermo.

## Aperto
- Come `0x001f05b8` usa il guadagno nel mixer.
- `[Da chiarire]` a quale dei minigiochi corrisponde ciascuna funzione di vittoria.

## Misure in gioco e porting (2026-12-13) — [Verificato]
Stato (`*0x002f56c8`) e brano (oggetto dei suoni, `+0x334`) letti dalla RAM.
- I brani **non si ripetono**: a brano finito lo stato si ricalcola. In battaglia continua il tema che c'era (mappa o
  iniziale); finito quello parte un sottofondo a caso.
- Dal menu principale la mappa non cambia brano: `Intro` (6) ha priorità sul tema della mappa (7).
- `music_intro` parte con la schermata del titolo, dopo i filmati.
- La voce `music_theme` del registro indica `Theme_Default.ogg`, che non esiste: il file è quello di `0x0013a8a0`.
  Il porting non lo sceglieva: al primo dialogo il caricamento falliva, lo stato restava 0 e **la musica taceva** fino
  alla chiusura. Corretto (`Audio::SetConversation`); un brano non letto ora conta come finito.
- Il porting passava a «sta per vincere o perdere» a metà brano; il gioco lo calcola solo a brano finito. Corretto.

## Verifica dei richiami nel porting (2026-12-13)
[Letto] Tutte le chiamate a `0x00212b70` (suona per nome) e tutti i riferimenti ai nomi `snd_` nell'eseguibile,
confrontati con i richiami del porting. Condizioni e nomi:

| Suono | Quando | Funzione |
|---|---|---|
| `snd_buttdown`, `snd_buttup` | pressione e rilascio dei widget con `asset_buttsound` | file dei menu |
| `snd_buttup` | scorrendo le liste di abilità, Tempio, taverna, missioni, eroe; +/- abilità | `vf23`, `vf24` |
| `snd_tick` | ogni secondo del turno a tempo | `cGameMenu::vf03` |
| `snd_damage` + `snd_forceendturn` | tempo scaduto | `0x00110060` |
| `snd_donategold` | abilità comprata al Tempio | `cBuyStatsMenu::vf11` |
| `snd_buy` | edificio, voce di taverna, compravendita, rendita raccolta | `cCityMenu::vf11`, `cTavernMenu::vf11`, `0x0014bb80`, `0x0014be30`, `0x0016bc20` |
| `snd_gold`, `snd_rebellion` | rendita maturata, città in rivolta | `0x0018de18` |
| `snd_voice_newspell` | il nuovo livello dà un incantesimo | `cLevelUpMenu::vf19` |
| `snd_questconv`, `snd_questconvclick`, `snd_questmessage`, `snd_voice_questcomplete` | dialoghi e missioni | `0x00109be8`, `0x0010a060`, `0x0013eed8`, `0x00193908` |
| `snd_cascade1..6`, `snd_heroiceffort`, `snd_redskull`, `snd_wildcard`, `snd_manadrain`, `snd_resistspell`, `snd_extrainput`, `snd_voice_neardeath`, `snd_useitem` | battaglia | `0x001ab6d8`, `0x001ac2d8`, `0x001a9e78`, `0x00113a28`, `0x00186e48`, `0x00114688` |

- [Verificato in PCSX2] `snd_useitem` suona da `0x00114688` (scintilla dell’oggetto attivato), max una volta ogni 500 ms; lo sforzo eroico si sente solo per i giocatori umani.
- `snd_spell*`, `snd_howl`, `snd_stun`, `snd_stone`, `snd_misceffect` arrivano dagli script (`PLAY_SOUND`).

## Verifica delle richieste di musica (2026-12-13)
[Letto] Tutte le chiamate a `0x0013a2c0` (brano per stato) nell'eseguibile:

| Stato chiesto | Chi lo chiede |
|---|---|
| 0 tema di conversazione | `0x00109878` (dialogo), `cCreditsMenu::vf19` |
| 1 / 2 vittoria, sconfitta | `cVictoryMenu::vf19`, `0x00102a68`, `0x0012c9c0`, `0x00152e68` |
| 5 boss | `0x00166268` |
| 6 iniziale | `0x00157700` |
| 7 mappa | `cMapMenu::vf19` |
| 8 sottofondo | avvio di battaglia `0x0010fa60`, cattura `0x00102820`, forgia `0x0012c790`, studio `0x00152bf8` |

Nel porting mancavano vittoria e sconfitta di cattura, forgia e studio, la vittoria della sfida a due, il tema dei
titoli di coda e la ripartenza dopo il volume a 0 (`0x00177900`). [Ipotesi] nei titoli il tema è il predefinito,
non essendoci interlocutori.
