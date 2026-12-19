<h1 align="center">
  <img src="images/WARGSTONE%20logo%20dark.png" alt="Wargstone" width="600">
</h1>

Reverse engineering and decompilation of *Puzzle Quest: Challenge of the Warlords* (PS2, PAL version `SLES_549.95`),
with a native PC program (SDL3) that reproduces its behaviour. The decompilation is functional: the code reproduces the
behaviour, not the binary.

The repository **does not contain the game** or any of its files: to use the program you need your own copy of the disc.
This is an unofficial project, not affiliated with the authors or the publisher of the game.

## Status
The program in `port/` is playable: campaign (map, travel, quests, dialogues, sieges, runes), battles, the Citadel and
its minigames, shops, new hero, two-player duel, the story scenes and the end credits, intro movies, music and sound,
saving. Menus, map, battle and the main
screens have been compared on screen with the original running in PCSX2.

Additions over the original:

**Display**
- **16:9** (default). Map, battles and minigames use the whole width; the monster encounter shows hero against monster
  over the map; victory and defeat keep the battle behind them; the title, main menu, single player, local multiplayer,
  records, Citadel and end credits screens fade into the sides with a soft halo. The intro movies stay in 4:3;
- **enhanced rendering** (default): the game is drawn at the window or screen resolution instead of 1024x768, so pictures
  larger than their place, such as portraits, keep their detail; "original" is one click away;
- resizable window and full screen (Alt+Enter).

**Extras** (the bolder changes, in their own tab of the F1 menu; off by default unless noted)
- **16:9 dialogues** (on by default, remastered): the backdrop takes the whole width and the portraits grow with it, using either the original art or
  a **remastered** version enlarged on your computer (see "Remastered pictures"). The illustrated story scenes follow
  the same choice: their paintings take the whole width, with the text below;
- **improved path** on the map (on by default): instead of the thick line, small white lights with a trail of sparks
  flow along the roads from your hero to the place under the cursor, also while travelling.

**Game** (all can be changed at any time, also in the middle of a campaign)
- **difficulty**, which the original sets only from the single player menu;
- **animation speed** on the board (1x, 1.5x, 2x); the turn timer stays in real time;
- **move hint** after 5 or 10 seconds without input (off by default);
- **dialogue text** letter by letter, as in the original, or all at once;
- tutorial on or off.

**Two-player duel**
- one pad per player, and a distinct red cursor for the second one;
- both players may use the same hero, and who starts is drawn at random;
- its own turn time limit, with longer choices (20, 25, 30 seconds);
- when it ends, back to the choice of heroes.

**Languages and controls**
- **five languages** (English, French, German, Italian, Spanish), switchable at any time;
- **options menu** (F1) and remappable keyboard keys;
- the pause menu opens on "Resume game".

**Saving**
- **PC save files**, one per hero, with a backup copy; an existing PS2 save can be imported;
- the game always saves by itself (the original autosave switch is not shown), without stopping the animations.

Still missing, among other things: a test of the package on a clean PC and a full test of a long campaign.

## Playing
Windows 11 (the only system tested). You need the image of your own disc, `.chd` or `.iso`, PAL version
`SLES-54995`; other versions are refused.

1. Unzip the package into any folder and start `wargstone.exe`.
2. The first time, drop the disc image on the window, or click the box to choose it. The log shows what is being done.
3. The window then makes the remastered pictures (see below); this needs a graphics card with Vulkan, and without one
   the game starts with the original art. If the process is interrupted, it resumes at the next start.
4. Press "Play". From then on the game starts directly.

No other program is needed, and the image is only read. No ready-made package is published yet: it is built from the
sources (see "Building").

### Where things are kept
Everything is in `%APPDATA%\Wargstone\Wargstone\`:

| Folder | Contents |
|---|---|
| `data/` | game data prepared from your disc; delete it to run the installation again |
| `saves/` | your heroes and records, one file each |
| `remaster/` | the remastered backdrops and story paintings made on your computer |

## Building requirements
- C++20 compiler (llvm-mingw, clang), CMake 3.20 or later, Ninja;
- SDL3 3.4.22 (`mingw` package);
- for the package and the analysis tools: Python 3.11; for the analysis only, also `chdman`, Java and
  [unluac](https://sourceforge.net/projects/unluac/).

## Building
```sh
cmake -S . -B build -G Ninja -DCMAKE_PREFIX_PATH=<SDL3 folder>
cmake --build build
ctest --test-dir build
py -3.11 tools/package.py   # optional: the zip to distribute, in build/dist/
```
Without SDL3, only the `decomp/` library and the tests are built. The package holds the program, Real-ESRGAN and the
licences: no game data.

## Preparing the data by hand (for development)
Players do not need this: it is how the data are extracted for analysis. From the repository root, in Git Bash. Everything goes into `analysis/`, which Git ignores.

```sh
# 1. Disc image (with an .iso, skip this step and use that file in place of wargstone.bin)
mkdir -p analysis/image
chdman extractcd -i original/<game>.chd -o analysis/image/wargstone.cue -ob analysis/image/wargstone.bin

# 2. Contents of DATA.PAK, which in this version starts at sector 600000
py -3.11 tools/pak.py analysis/image/wargstone.bin --offset $((600000*2048)) --extract analysis/pak

# 3. Images to PNG
py -3.11 tools/ps2_texture.py analysis/pak analysis/png

# 4. Lua scripts
py -3.11 tools/decompile_lua.py analysis/pak analysis/lua_src --java <java.exe> --jar <unluac.jar>
```

Extraction does not overwrite existing files. The intro movies are read directly from the files extracted in step 2.

### Saves (optional)
To carry on with your own heroes, extract the save from a PCSX2 memory card (the card is only read):

```sh
py -3.11 tools/ps2_memcard.py <card.ps2> --only BESLES-54995 --extract analysis/save/user
```

The program saves to its own files in the user folder (on Windows `%APPDATA%\Wargstone\Wargstone\saves`): one file per
hero and one for the records. On first run it imports the save extracted above. The memory card is never written.

## Running from the build folder
```sh
build/port/wargstone
```
The program first looks for `analysis/` in the current folder and above the executable; without it, it uses the installed
data or opens the first-run window. Options: `--data FOLDER` (the folder holding `pak/`, `png/` and `lua_src/`),
`--save FILE` (PS2 save to import), `--saves FOLDER` (where to keep the saves; the other folders go next to it). The
program has no console window: redirect its output to read the diagnostic messages.

## Controls
| Keyboard | PS2 pad | Main use |
|---|---|---|
| W A S D, arrows | D-pad | menus, cursor |
| Space, Enter | cross | confirm, choose |
| Esc, Backspace | triangle | cancel, close |
| F | square | the screen's second command |
| R | circle | "More info" |
| Q, E | L1, R1 | tabs, inventory and quests, spells |
| 1, 3 | L2, R2 | |
| P | Start | pause, menu |
| Tab | Select | |
| F1 | | program options |
| F12 | | debug menu |
| Ctrl+B | | switch between original and remastered backdrops (16:9 only) |
| Alt+Enter | | full screen |

What each pad button does is shown on screen: with the pad's symbols after a pad was used, with keyboard keys (the ones
assigned) after the keyboard was used. Keyboard keys can be changed in the "Controls" tab of the F1 menu; arrows,
Enter, Esc and Backspace are fixed.
The mouse works in the menus: point to highlight, left click to choose (also on the key symbols), right click to go
back, wheel or scrollbar to scroll the lists. In battle and minigames click a gem and then its neighbour, or drag it;
click a spell, then its target. On the map click a place to travel there, or your own to open
its menu; the view scrolls when the pointer reaches the edges. In the F1 menu click tabs, rows and the « » arrows,
and use the wheel on long tabs.
Esc goes back or closes what is open; with nothing to close, on the map, in battle and in the trials it opens the pause.

The F1 menu has five tabs:

| Tab | Settings |
|---|---|
| Game | language, intro movies, difficulty, animation speed, move hint, dialogue text, tutorial, quit |
| Video | full screen, vertical sync, aspect ratio, rendering (original or enhanced) |
| Sound | music and effects volume |
| Controls | vibration, keyboard keys |
| Mods | 16:9 dialogues (off, with the original art, or remastered), improved path |

Settings are kept between sessions.

## Remastered pictures
The dialogue backdrops on the disc are 512x256 and the paintings of the story scenes 512x315. They are enlarged on your
computer with [Real-ESRGAN](https://github.com/xinntao/Real-ESRGAN) and shown by the "Remastered" choice (F1, "Mods",
"16:9 dialogues"), which has an effect in 16:9 only.

The package includes Real-ESRGAN (program and `realesrgan-x4plus` model, in `upscaler/`), taken unchanged from its
[official release](https://github.com/xinntao/Real-ESRGAN/releases/tag/v0.2.5.0): nothing is downloaded by the game.
The pictures are made right after the data are prepared from your disc (or at the next start, if the data were already
there), whatever the choice, and kept in `remaster/`; the choice in F1 only switches between the two versions, and
"Remastered" is the default. On screen the enlarged picture is laid over the original one at 40%, for a soft result.

- If the process is interrupted (window closed, computer switched off), it resumes at the next start with the missing
  pictures; a missing picture is shown with the original art.
- It needs a graphics card with Vulkan. After three failed starts the game stops trying and uses the original art.

For a build of your own, copy `realesrgan-ncnn-vulkan.exe`, `vcomp140.dll` and the `models/` folder from that archive
into an `upscaler/` folder next to `wargstone.exe`.

The enlarged pictures are still the game's art: do not distribute them. Licences of the tool and of the model:
[THIRD_PARTY_LICENSES.md](THIRD_PARTY_LICENSES.md).

## Layout
| Folder | Contents |
|---|---|
| `decomp/` | reconstructed game logic, with no platform dependencies |
| `port/` | native program |
| `tools/` | data extraction, analysis, comparison with PCSX2 |
| `tests/` | checks |
| `third_party/` | Lua 5.0.2 and libchdr sources; licence texts of the other components |
| `original/`, `analysis/` | game image and extracted files, not versioned |

## Licence
[MIT](LICENSE), Copyright (c) 2026 SeventySixx. It covers only the original contribution of this project: it grants no
rights over the game, its names, assets, text, data or code, which remain with their respective owners, even where the
project reconstructs their behaviour or quotes them. Third-party components keep their own licences: see
[THIRD_PARTY_LICENSES.md](THIRD_PARTY_LICENSES.md).
