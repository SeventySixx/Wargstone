# Technical notes

Summary of the technical work on *Puzzle Quest: Challenge of the Warlords* (PS2) and of what is needed to work on this
project. State as of 2026-12-20. Addresses are virtual addresses in the game executable.

Confidence marks: **verified** (checked against the running game or the data), **read** (taken from the disassembly or
decompilation, not tried in game), **hypothesis**, **open**.

## 1. Goal and rules

- Functional decompilation: the C++ code reproduces the behaviour of the game, not its binary. A native PC program
  (SDL3) is built on top of it.
- Only the PAL version is analysed: `SLES_549.95` (serial SLES-54995, version 1.00, five languages).
- No game files, dumps, decompiler listings or game scripts go into the repository. Original images are read-only.
- Code, identifiers and comments are in English. Every reconstructed function names its original address.
- Class names are original (from RTTI); method and field names are reconstructed.
- Verification in the emulator is by sample: always for a new mechanism, an ambiguous decompilation or a central
  function; not for simple functions read on the disassembly.
- The original game's own bugs are reproduced, not silently fixed (see section 9).

## 2. The disc and the executable

| File | Bytes | SHA-1 |
|---|---|---|
| Disc image (CHD extracted, matches Redump 15590) | 1425866752 | `f8c0a3798b3f83b3012a774acee128d2489a0689` |
| `SLES_549.95` | 2081468 | `fd72dc5390935d0669512ff86dbab8ae4242a678` |

- DVD with `SYSTEM.CNF`, `SLES_549.95`, `MODULES/` (IOP) and `DATA.PAK` (176091136 bytes at LBA 600000) (**verified**).
- ELF32, little endian, MIPS R5900, entry `0x0023b308`, one `LOAD` segment at `0x00100000`; `.text` is `0x1bd200`
  bytes. No symbol table. Seven DVP (VU) overlays, not analysed.
- C++ compiled with GCC 2.x (**hypothesis**: 2.95), g++ v2 RTTI, Boost, Lua 5.0.2, Sony libraries.
- Vtables have 8-byte entries; the first is `{0, typeinfo function}`, and the object's vptr points to it.
- 211 classes recovered from RTTI, 134 with a base, 193 with a vtable. Main hierarchies: `cSageMenu` (screens),
  `cWindow` (widgets), `cAsset` (resources), `cFeature` (map elements), `cCharacter` (`cHero`, `cMonster`).
- Ghidra 12.2 with ghidra-emotionengine-reloaded 2.1.39: about 6000 functions, 97% of `.text` disassembled.
  `tools/class_hierarchy.py`, `tools/ghidra_symbols.py` and `tools/ghidra/*.java` rebuild the symbols.

### Engine and scripts

- `0x001b2e30` registers 191 C++ functions as Lua globals (battle, grid, `QUEST_*`, `TUTORIAL_*`);
  `tools/lua_bindings.py` lists them. The scripts call 161 of them and define 89 `On...` events.
- Open: seven functions are called with an argument count different from what the C++ checks
  (`ADD_ANIMEFFECT_TO_GRID`, `ADD_EFFECT_TO_CHARACTER`, `ADD_EFFECT_TO_GRID`, `QUEST_COMPLETE_PART`,
  `QUEST_MESSAGE_CALLBACK`, `QUEST_SET_VISIBILITY`, `SUBTRACT_MANA_AIR`).

## 3. File formats

All integers are little endian.

**`DATA.PAK`** (`tools/pak.py`, `port/Install.cpp`): header of four `u32` (directory bytes, table bytes, version,
table offset `0x800`), then a depth-first table and the names. Folder record: `{name, files, 0, subfolders, 0}`; file
record: `{name, sector, bytes}`, sectors of 2048 bytes from the start of the archive. 4494 files, 68 folders.

**Scripts** (`.lua`): 537 files of precompiled Lua 5.0 bytecode with debug information, 4-byte `int` and `size_t`,
4-byte `lua_Number` (float). The program runs them with its own Lua 5.0.2; at installation the string lengths are
widened to the host `size_t`. For analysis they are decompiled with unluac (`tools/decompile_lua.py`).

**`.xml`**: binary, not text (`decomp/BinaryXml`, `tools/xml_binary.py`). `u32` offset of the string block, `u32` data
length, then nodes and UTF-16LE strings. An element is a `0x18`-byte header (name, child count), an 8-byte entry per
child (type: 1 attribute, 2 element, 3 text) and the children.

**Images** (`.png`, `.jpg`, `.bmp`, `.tga` are all the same format): 10-byte header (width, height, logical width,
logical height, `01 01`), 8-bit indices in GS swizzled order (PSMT8), 256 RGBA colours in CSM1 order, full alpha
`0x80`. 309 images. `tools/ps2_texture.py`.

**Fonts**: `Assets/Fonts/<name>.xml` plus image; `Font.xml` and `StartupFont.xml` of each language give file, colour and
`yoffset`. No scaling; the first glyph advances by `leading + trailing` (`0x0022ce78`, `0x0022cb10`).

**Sounds**: mono PS2 ADPCM in 16-byte blocks. `.wav` has a 12-byte header (rate, format, block count); `.ogg` has no
header and runs at 44100 Hz. `tools/audio.py`.

**Movies** (`.pss`): MPEG-2 program stream, 16-bit PCM audio in `0xBD` packets. Only the `PAL/` ones are used. Decoded
by `decomp/Mpeg2` and `decomp/PssFile`. The code tables are generated from Annex B of ITU-T H.262 by
`tools/mpeg2/tables_from_h262.py`.

**PS2 save** (`BESLES-54995`, 90872 bytes; `decomp/HeroSave`): `0x3f3`, CRC-32 of the payload, payload length, then
11 blocks of 8260 bytes (used bytes, 32 UTF-16 characters of name, `0x2000` of data). Block 0 is `Settings`
(**open**, not decoded), the other ten are heroes. The hero record (written by `0x0018e540`) is read and rewritten
byte for byte (**verified**). High score table: 4720 bytes, 20 entries of 236.

**PC save** (`port/PcSave`, ours): `hero-N.wshero` and `records.wshs`: `WGSV`, version 1, type, position, length, the
unchanged game record, CRC-32. `.bak` previous version, `.bad` damaged file set aside, `.deleted` removed hero.

## 4. Decompiled modules (`decomp/`)

No platform code and no drawing or audio: the modules return rectangles, texts, events and gains.

| Area | Modules |
|---|---|
| Battle and board | `cGridManager`, `BoardRewards`, `BattleLoop`, `BattleSetup`, `TurnOrder`, `Spells`, `StatusEffects`, `MonsterAI`, `cGemMovement` |
| Hero | `cHero`, `HeroProgress`, `HeroSave`, `cHiScoreTable` |
| Map and quests | `WorldMap`, `CityMenu`, `Citadel`, `Shop`, `Quests`, `QuestWorld`, `QuestHost`, `cConversation` |
| Minigames | `ForgePuzzle`, `SpellStudy`, `CapturePuzzle`, `RuneKeeper`, `RuneTable` |
| Presentation | `cMenu`, `cSprite`, `cSpecialEffect`, `cParticleSystem`, `cMusicManager`, `cCutScene`, `cOptionsManager` |
| Screens | `menus/`: `cSageMenu`, `cMenuStack` and one class per screen |
| Data | `BinaryXml`, `GameData`, `TextLibrary`, `ScriptHost` |

Useful facts:

- Hero gold is at `cHero+0x80`, capped at 99999, and is written in several places (shop `0x0014bb80`/`0x0014be30`,
  board `0x001acd38`, victory `0x00159ca0`, quest reward `0x0013fec8`, city taxes `0x0016bc20`, scripts).
- The board state is at `cGridManager+0x348`; `BattleLoop` follows its order and is not a single original function.
- Quests are an XML (conditions, battles) plus a Lua state machine driven by `0x001a0368`.
- A rune is an item whose code is `J` + base + modifier + power; it uses the Lua table `JXXX` (`0x00199948`).

## 5. The native program (`port/`)

`main.cpp` (window, input, screen stack, options), `Graphics`, `Battle`, `Campaign`, `MapView`, `Puzzle`, `Scene`,
`Effects`, `Movies`, `Audio`, `Tutorial`, `Credits`, `SettingsOverlay` (F1 menu), `PcSave`, `Install`, `Setup` (first
run), `Remaster`.

- The page is 1024x768 game points, drawn at window resolution ("enhanced") or 1:1 ("original"). Rebuilt 16:9 uses a
  1366-point wide page (`WideLayout.hpp`).
- Settings are in `save/port/settings.txt` under the data folder.
- User data on Windows: `%APPDATA%\Wargstone\Wargstone\` (`data/`, `saves/`, `remaster/`).
- Log (`port/Log`): every `SDL_Log` message, crashes and uncaught exceptions go to `wargstone.log` in that folder
  (previous run: `wargstone.old.log`), with the home folder written as `~`. With `--shot` only if `--log DIR` is given.
- RecompLauncher (`recomplauncher.json`, shipped in the zip): with `RECOMPLAUNCHER_DATA` set everything goes there
  (`port/UserFolder`); `--prepare --game=IMAGE` is its setup step (`port/Prepare`), which leaves `data/prepared.txt`.
  Raise `kLayout` when what the installation writes changes.
- Version number: `project(... VERSION x.y.z)` in `CMakeLists.txt`, shown in the F1 menu.

### First run

`Setup` shows a window that takes the player's `.chd` (libchdr) or `.iso`, checks for `SLES_549.95`, extracts
`DATA.PAK`, converts the images and prepares the scripts into `data/`. Then `Remaster` enlarges the dialogue backdrops
(512x256) and story paintings (512x315) with Real-ESRGAN `realesrgan-x4plus` (needs Vulkan); on screen the result is
laid over the original at 40%. The process resumes if interrupted and gives up after three failures.

### Additions over the original

Bold changes are in the "Mods" tab of the F1 menu; small ones stay in their natural tab.

| Option | Default | Notes |
|---|---|---|
| Aspect ratio | 16:9 | 4:3 available |
| 16:9 mode | rebuilt | or "PS2 original": the 4:3 picture stretched, no 16:9 additions |
| 16:9 dialogues | remastered | off, original art, remastered; rebuilt mode only |
| Path trail | on | trail of lights instead of the thick line |
| "Quit game" and "Recomp Settings" buttons | always | main menu; command 0 of the original screen, and port command 101 (opens F1) |
| Move hint | off | 5, 10, 20 or 30 seconds, fades in |
| Voice volume | as effects | story narration and `snd_voice_*` |
| Animation speed | 1x | 1.5x, 2x; the turn timer stays real |

Also: difficulty at any time, instant dialogue text, two-player duel with one pad each, five languages, mouse support,
keyboard remapping, L3 + R3 on a pad to open the options (Select is used by the shop), automatic saving with an icon.

## 6. Building, testing, packaging

Requirements: C++20 (llvm-mingw clang), CMake 3.20+, Ninja, SDL3 3.4.22 (mingw package), Python 3.11 for the tools.
Without SDL3 only `decomp/` and the tests are built.

```sh
cmake -S . -B build -G Ninja -DCMAKE_PREFIX_PATH=<SDL3 folder>
cmake --build build
ctest --test-dir build
py -3.11 tools/package.py    # build/dist/Wargstone-<commit>.zip: program, Real-ESRGAN, licences
```

Many tests read the extracted game data in `analysis/`.

### Extracting the data for development

```sh
chdman extractcd -i original/<game>.chd -o analysis/image/wargstone.cue -ob analysis/image/wargstone.bin
py -3.11 tools/pak.py analysis/image/wargstone.bin --offset $((600000*2048)) --extract analysis/pak
py -3.11 tools/ps2_texture.py analysis/pak analysis/png
py -3.11 tools/decompile_lua.py analysis/pak analysis/lua_src --java <java> --jar <unluac.jar>
py -3.11 tools/ps2_memcard.py <card.ps2> --only BESLES-54995 --extract analysis/save/user   # optional
```

### Driving the program without a window

```sh
build/port/wargstone --saves DIR --keys - --shot screen.png
```

Each line on standard input is a comma-separated list of keys; after each line the screen is saved and the top menu is
printed; `quit` closes. Keys: `up down left right a b x y back start left_bumper right_bumper`, `wait`, `auto*N`,
`click:X:Y`, `splash`, `scene:NAME`, `goto:PLACE`, `meet:MONSTER`, `f1`. `--icons keys` shows keyboard symbols.
In this mode the format is 4:3, settings are neither read nor written and some options are off.
`SDL_AUDIO_DRIVER=dummy SDL_LOGGING=app=debug` logs the tracks and sounds. The program has no console: redirect the
output to read messages.

## 7. Dynamic analysis

- PCSX2 2.8.2 built with a debug server (third-party project hkmodd/PCSX2-MCP, adapted by
  `tools/pcsx2_mcp_adapt.py`), listening on localhost only, without authentication.
- `tools/pcsx2_play.py` presses pad buttons and takes screenshots; `tools/compare_screen.py` puts game and port side by
  side.
- `tools/pcsx2_trace_battle.py`, `pcsx2_trace_board.py` and `pcsx2_trace_effects.py` record a battle;
  `build/replay_battle` and `build/replay_board` replay it on our code and report the first divergence.
- Useful addresses: players `*0x002F5A68` (records of `0xa8` bytes), grid `*0x002F60B8`, cursor `0x002f919c` and
  `0x002f91a0`, monster AI `*0x002f5948`, spell table `*(*0x002f5d08)`.
- The quickest way to test a case is to write the wanted state into memory (mana, gems, effects) and ask for a single
  action.
- The game saves by itself on quit and after battles: back up the memory card first.

## 8. Verification state and open points

Compared on screen with the original: menus, map, battle, shop, Citadel, tavern, siege, quests, level up, dialogues and
the intro. Not compared: capture screen, companion banner, movies frame by frame, audio by ear.

Not yet tried: the package on a clean PC, a complete long campaign, Linux and Steam Deck (the remaster tool launch and
the first-run window text are Windows only; file-name case would need checking).

Open: the `Settings` block of the PS2 save; `[STATUS_DURATION1-3]` and `[TESTCOMPLETE]` texts; where the original passes
turn number 1 to lesson scripts.

## 9. Bugs of the original game

Reproduced as they are. All **read**, none fixed.

| Where | Defect | Effect |
|---|---|---|
| `SKLO.lua`, `SDDI.lua` | undefined variables in `CastSpell` | none / missing animation on the enemy |
| `0x0019fda8` | `notaward` compares with the value of `award` | latent: no quest uses it |
| `0x00193530` | starting percentage written in the entry after the new one | with 4 quests it writes past the list |
| Quests `Q1Q0`, `Q2G1`, `QP01`, `Q3W2`, `QU02`, `Q0S4` | messages with undefined variables | the message does not appear |
| `Q3I3`, `Q3W2` | `QUEST_COMPLETE_PART` with two arguments | the call is ignored |
| `Q3W2`, `Q0Q2`, `Q0I4`, `Q0Q7`, `Q0Q0` | wrong or undefined variables | mostly invisible; empty progress text in `Q0Q0` |
| `IGPK.lua`, `OnReceiveXP` | returns 0 outside battle | experience from rewards and quests is lost while worn |
| `0x0014e620`, `0x0014be30` | selling a rune item reads past the item table | **hypothesis**: 1 gold, item kept, repeatable |
