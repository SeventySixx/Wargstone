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

**Display**
- **16:9** for map, battles and minigames (the other screens stay in 4:3 between black bars);
- **enhanced rendering** (default): the game is drawn at the window or screen resolution instead of 1024x768, so pictures
  larger than their place, such as portraits, keep their detail; "original" is one click away;
- resizable window and full screen (Alt+Enter).

**Extras** (the bolder changes, in their own tab of the F1 menu, off by default)
- **16:9 dialogues**: the backdrop takes the whole width and the portraits grow with it, using either the original art or
  a **remastered** version enlarged on your computer (see "Remastered backdrops").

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

The F1 menu has five tabs:

| Tab | Settings |
|---|---|
| Game | language, intro movies, difficulty, animation speed, move hint, dialogue text, tutorial, quit |
| Video | full screen, vertical sync, aspect ratio, rendering (original or enhanced) |
| Sound | music and effects volume |
| Controls | vibration, keyboard keys |
| Extras | 16:9 dialogues: off, with the original art, or remastered |

Settings are kept between sessions.

## Remastered backdrops
Optional. The dialogue backdrops on the disc are 512x256. The "Remastered" choice enlarges them on your
computer with [Real-ESRGAN](https://github.com/xinntao/Real-ESRGAN): the first time, the game prepares them and keeps them
next to the saves. On first use the game asks to download the tool (45 MB, checked by SHA-256) from its official
release; it can also be placed by hand: it needs `realesrgan-ncnn-vulkan.exe` and its `models/` folder (from the
[official release](https://github.com/xinntao/Real-ESRGAN/releases/tag/v0.2.5.0)) in `analysis/upscaler/`, or in an
`upscaler/` folder next to the program, and a graphics card with Vulkan. Without it the other choices work as usual. Licences:
[THIRD_PARTY_LICENSES.md](THIRD_PARTY_LICENSES.md).

## Layout
| Folder | Contents |
|---|---|
| `decomp/` | reconstructed game logic, with no platform dependencies |
| `port/` | native program |
| `tools/` | data extraction, analysis, comparison with PCSX2 |
| `tests/` | checks |
| `third_party/` | Lua 5.0.2 sources; licence texts of the other components |
| `original/`, `analysis/` | game image and extracted files, not versioned |

## Licence
[MIT](LICENSE), Copyright (c) 2026 SeventySixx. It covers only the original contribution of this project: it grants no
rights over the game, its names, assets, text, data or code, which remain with their respective owners, even where the
project reconstructs their behaviour or quotes them. Third-party components keep their own licences: see
[THIRD_PARTY_LICENSES.md](THIRD_PARTY_LICENSES.md).
