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
its minigames, shops, new hero, two-player duel, intro movies, music and sound, saving. Menus, map, battle and the main
screens have been compared on screen with the original running in PCSX2.

Additions over the original:
- **16:9** for map, battles and minigames (the other screens stay in 4:3 between black bars);
- **five languages** (English, French, German, Italian, Spanish), switchable at any time;
- **options menu** (F1) and remappable keyboard keys;
- **PC save files**, one per hero, with a backup copy;
- two-player duel with one pad per player, shorter turn time limits and a distinct cursor for the second player.

Still missing, among other things: a ready-to-run package (data preparation is manual) and a full test of a long
campaign.

## Requirements
Tested on Windows 11 only.

- C++20 compiler (llvm-mingw, clang), CMake 3.20 or later, Ninja;
- SDL3 3.4.22 (`mingw` package);
- Python 3.11;
- to prepare the data: `chdman` (if the disc image is a `.chd`), Java and
  [unluac](https://sourceforge.net/projects/unluac/).

## Building
```sh
cmake -S . -B build -G Ninja -DCMAKE_PREFIX_PATH=<SDL3 folder>
cmake --build build
ctest --test-dir build
```
Without SDL3, only the `decomp/` library and the tests are built.

## Preparing the data
From the repository root, in Git Bash. Everything goes into `analysis/`, which Git ignores.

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

## Running
```sh
build/port/wargstone
```
The program looks for `analysis/` in the current folder and above the executable. Options: `--data FOLDER` (the folder
holding `pak/`, `png/` and `lua_src/`), `--save FILE` (PS2 save to import), `--saves FOLDER` (where to keep the saves).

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
| Alt+Enter | | full screen |

What each pad button does is shown on screen. Keyboard keys can be changed in the "Controls" tab of the F1 menu; arrows,
Enter, Esc and Backspace are fixed.

The F1 menu has five tabs: General (language, intro movies, quit), Video (full screen, vertical sync, aspect ratio, original or enhanced rendering),
Sound (volumes), Game (difficulty, animation speed, move hint, dialogue text, tutorial) and Controls (vibration, keys).

## Layout
| Folder | Contents |
|---|---|
| `decomp/` | reconstructed game logic, with no platform dependencies |
| `port/` | native program |
| `tools/` | data extraction, analysis, comparison with PCSX2 |
| `tests/` | checks |
| `third_party/` | Lua 5.0.2 (MIT licence) |
| `original/`, `analysis/` | game image and extracted files, not versioned |

## Licence
[MIT](LICENSE), Copyright (c) 2026 SeventySixx. It covers only the original contribution of this project: it grants no
rights over the game, its names, assets, text, data or code, which remain with their respective owners, even where the
project reconstructs their behaviour or quotes them. The code in `third_party/` keeps its own licence.
