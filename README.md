<p align="center">
  <img src="images/logo.png" alt="Wargstone" width="600">
</p>



Wargstone is a reverse-engineering project based on the PS2 version of *Puzzle Quest: Challenge of the Warlords* (PAL, `SLES-54995`). The aim is to run the game natively on PC while keeping the characteristics of the PS2 release.

The port is written in C++20 and uses SDL3. The decompilation is functional: it reproduces the behaviour of the game, not its original binary.

**You need your own copy of the game.** No game data or assets are included in this repository or in the distribution package.

[Status](#status) · [Features](#features) · [Playing](#playing) · [Controls](#controls) · [Building](#building) · [Licence](#licence)

## Status

The port is fully playable. The campaign, world map, quests, dialogues, sieges, runes, battles, Citadel, minigames, shops, hero creation and local multiplayer are implemented, along with the story scenes, credits, intro movies, music, sound and saving.

A full test of a long campaign and a test of the distribution package on a clean PC are still pending.

## Features

Besides the original game features, Wargstone includes a few additions and changes for PC. Most can be configured in the F1 menu.

### Graphics

- Even the PS2 version of the game deserved a proper 16:9 mode. Wargstone introduces a fully reworked widescreen layout for the world map, battles, minigames, encounter screens, and victory and defeat screens. Only intro movies retain the 4:3 aspect ratio.
- The PS2 original 16:9 mode that simply stretches the 4:3 picture is still available.
- Enhanced rendering at the window or screen resolution, rather than the original 1024 × 768.
- Resizable window and fullscreen mode (`Alt+Enter`).

Rebuilt 16:9 layouts and enhanced rendering are enabled by default. Original rendering is still available.

### Optional changes

These settings are in the Mods tab of the F1 menu:

| Setting | Description | Default |
| --- | --- | --- |
| 16:9 dialogues | Full-width dialogue backdrops, larger portraits and full-width story paintings with text below. Original or remastered artwork can be selected. | Remastered |
| Path trail | Small animated lights with a trail of sparks replace the thick line on the map, both when previewing a route and while travelling. | On |

The main menu also has two extra buttons below "Settings": **Recomp Settings**, which opens the F1 menu, and **Quit game**, which asks for confirmation. When started from RecompLauncher in Big Picture mode (`RECOMPLAUNCHER_MODE=bigpicture`) the game opens full screen, without changing the saved setting.

See [Remastered artwork](#remastered-artwork) for details on upscaling.

### Gameplay

- Difficulty can be changed during a campaign, without returning to the main menu.
- Board animations can run at 1×, 1.5× or 2× speed. The turn timer is unaffected.
- Optional move hints after 5, 10, 20 or 30 seconds of inactivity. The two cells to swap are highlighted. Off by default.
- Dialogue text can appear letter by letter, as in the original, or all at once.
- The tutorial can be enabled or disabled at any time.

### Local multiplayer

- One controller per player, with a red cursor for the second player.
- Both players can select the same hero.
- The starting player is chosen at random.
- A separate turn timer, with additional options of 20, 25 and 30 seconds.
- Return to the hero selection screen after a duel.

### Language, sound and controls

- All five languages from the PAL release: English, French, German, Italian and Spanish. The language can be changed at any time.
- An options menu (F1, or both sticks pressed on a controller) and configurable keyboard controls.
- Separate volume controls for music, effects and voices, including story narration and battle calls.
- The pause menu opens on Resume game by default.

### Saving

The port uses its own save files, one per hero, with backup copies. Saving is automatic and does not interrupt animations. The original autosave switch is no longer shown.

Existing PS2 saves can also be imported.

## Playing

### Requirements

- Windows 11 (the only operating system tested so far).
- An ISO or CHD image of your own PAL disc, `SLES-54995` (`SLES_549.95`). Other releases are not supported.
- A Vulkan-compatible graphics card if you want to use remastered artwork.

### First run

1. Extract the package and run `wargstone.exe`.
2. Drag your disc image onto the window or click the box to select it. The log shows the progress of data preparation.
3. The application then prepares the remastered images. If the process is interrupted, it resumes on the next launch. If Vulkan is unavailable, the original artwork is used.
4. Click Play. From then on, the game starts directly.

No additional software is needed. The disc image is only read and is never modified.

The package is on the [Releases](https://github.com/SeventySixx/Wargstone/releases) page. It can also be built from source (see [Building](#building)).

### User files

All user data is kept in:

```text
%APPDATA%\Wargstone\Wargstone\
```

| Folder | Contents |
| --- | --- |
| `data/` | Data extracted from your disc. Delete this folder to run the setup again. |
| `saves/` | Hero saves and records, stored in separate files. |
| `remaster/` | Upscaled images generated on your PC. |

The same folder holds `wargstone.log` (the previous run is in `wargstone.old.log`): attach it when reporting a problem.

Started from RecompLauncher, all of this is kept in the game's own `recompdata` folder (`RECOMPLAUNCHER_DATA`) instead.


## Controls

| Keyboard | PS2 controller | Action |
| --- | --- | --- |
| W/A/S/D, arrow keys | D-pad | Navigation and cursor movement |
| Space, Enter | Cross | Confirm / select |
| Esc, Backspace | Triangle | Cancel / close |
| F | Square | Secondary command |
| R | Circle | More info |
| Q, E | L1, R1 | Tabs, inventory, quests and spells |
| 1, 3 | L2, R2 | |
| P | Start | Pause / menu |
| Tab | Select | |
| F1 | L3 + R3 | Options menu |
| F12 | | Debug menu |
| Ctrl+B | | Switch between original and remastered backdrops (rebuilt 16:9 only) |
| Alt+Enter | | Toggle fullscreen |

The on-screen button hints change depending on whether you last used a keyboard or a controller. Keyboard bindings can be changed under F1 → Controls. The arrow keys, Enter, Esc and Backspace are fixed.

### Mouse

- Menus: hover to highlight, left-click to select (including button hints), right-click to go back. Use the mouse wheel or scrollbar to scroll lists.
- Battles and minigames: click a gem and its neighbour, or drag it to swap. Click a spell and then its target.
- Map: click a destination to travel there, or your current location to open its menu. Move the pointer to the edges to scroll the map.
- Options: click tabs, rows or the « » arrows, and scroll longer tabs with the mouse wheel.

Esc goes back or closes the current screen. If nothing is open, it opens the pause menu on the map, in battles and during trials.

## Options

The F1 menu is available during the game. Changes are saved between sessions.

| Tab | Settings |
| --- | --- |
| Game | Language, intro movies, difficulty, animation speed, move hints, dialogue text, tutorial and quit |
| Video | Fullscreen, vertical sync, aspect ratio and rendering (original or enhanced) |
| Sound | Music, effects and voice volume |
| Controls | Vibration and keyboard bindings |
| Mods | 16:9 mode (rebuilt or PS2 original), 16:9 dialogues (off, original or remastered), path trail |

## Remastered artwork

The dialogue backgrounds on the PS2 disc are 512 × 256 and the story paintings are 512 × 315. The port uses [Real-ESRGAN](https://github.com/xinntao/Real-ESRGAN) to upscale them on your PC.

The package contains the executable and the `realesrgan-x4plus` model from the [official v0.2.5.0 release](https://github.com/xinntao/Real-ESRGAN/releases/tag/v0.2.5.0), unchanged. Nothing is downloaded by Wargstone.

Images are generated after the data has been extracted from the disc, or on the next launch if the data is already present. They are stored in `remaster/`, regardless of the artwork setting. The upscaled image is blended over the original at 40% opacity to keep the result soft.

You can switch between the original and remastered artwork under F1 → Mods → 16:9 dialogues. Remastered is selected by default and is only used in rebuilt 16:9 mode.

If the process is interrupted, it resumes with the missing images on the next launch. Original images are used wherever a remastered image is missing. Upscaling requires Vulkan; after three failed starts, Wargstone stops trying and uses the original artwork.

For a custom build, copy these files from the official Real-ESRGAN archive into an `upscaler/` folder next to `wargstone.exe`:

```text
upscaler/
├── realesrgan-ncnn-vulkan.exe
├── vcomp140.dll
└── models/
```

The upscaled images are still the game's artwork and must not be distributed. See [THIRD_PARTY_LICENSES.md](THIRD_PARTY_LICENSES.md) for the licences of the tool and model.

## Building

### Requirements

- C++20 compiler (llvm-mingw / Clang)
- CMake 3.20 or later
- Ninja
- SDL3 3.4.22 (MinGW package)
- Python 3.11 for packaging and analysis tools
- `chdman`, Java and [unluac](https://sourceforge.net/projects/unluac/) for analysis only

### Build and test

From the repository root:

```bash
cmake -S . -B build -G Ninja -DCMAKE_PREFIX_PATH="<SDL3 folder>"
cmake --build build
ctest --test-dir build
```

If SDL3 is not installed, only the `decomp/` library and tests are built.

### Package

```bash
py -3.11 tools/package.py
```

The ZIP is created in `build/dist/`. It includes the application, Real-ESRGAN and the licence files, but no game data.

### Running from the build folder

```bash
build/port/wargstone
```

The port looks for the `analysis/` folder in the current directory and above the executable. If it cannot find it, it uses the installed data or opens the first-run window.

| Option | Description |
| --- | --- |
| `--data FOLDER` | Data folder containing `pak/`, `png/` and `lua_src/` |
| `--save FILE` | PS2 save to import |
| `--prepare --game=IMAGE` | Install the data and make the pictures without a window, printing `progress` lines |
| `--saves FOLDER` | Custom save folder (the other user data folders are placed alongside it) |

The application has no console window. Redirect its output to read diagnostic messages.

## Development

### Preparing game data manually

This is only needed for development and analysis. Run the following commands from the repository root in Git Bash. All extracted files go into `analysis/`, which is ignored by Git.

```bash
# 1. Extract the CHD
# For an ISO, skip this step and use the ISO instead of wargstone.bin.
mkdir -p analysis/image
chdman extractcd -i "original/<game>.chd" -o analysis/image/wargstone.cue -ob analysis/image/wargstone.bin

# 2. Extract DATA.PAK (sector 600000 in the supported PAL release)
py -3.11 tools/pak.py analysis/image/wargstone.bin --offset $((600000*2048)) --extract analysis/pak

# 3. Convert textures to PNG
py -3.11 tools/ps2_texture.py analysis/pak analysis/png

# 4. Decompile Lua scripts
py -3.11 tools/decompile_lua.py analysis/pak analysis/lua_src --java "<java.exe>" --jar "<unluac.jar>"
```

Existing files are not overwritten. The intro movies are read directly from the files extracted in step 2.

### Importing PS2 saves

To import an existing PAL save from a PCSX2 memory card:

```bash
py -3.11 tools/ps2_memcard.py "<card.ps2>" --only BESLES-54995 --extract analysis/save/user
```

The save is imported on the first run. The port then uses its own save files in `%APPDATA%\Wargstone\Wargstone\saves`, with one file per hero and one for the records.

The memory card is never modified.

## Repository layout

| Directory | Contents |
| --- | --- |
| `decomp/` | Reconstructed game logic, without platform dependencies |
| `port/` | Native SDL3 application |
| `tools/` | Extraction, analysis, packaging and comparison with PCSX2 |
| `tests/` | Automated tests |
| `third_party/` | Lua 5.0.2, libchdr and third-party licence texts |
| `original/` | Original disc image (not versioned) |
| `analysis/` | Extracted game files (not versioned) |

## Respect copyright

*Puzzle Quest: Challenge of the Warlords* was developed by Infinite Interactive, with the PS2 version developed by Vicious Cycle Software. The game and all rights to it belong to their respective rights holders. Wargstone is an unofficial fan project. It is not affiliated with, endorsed by or sponsored by Infinite Interactive, Vicious Cycle Software, D3Publisher or Sony Interactive Entertainment. *Puzzle Quest*, *PlayStation* and other names belong to their respective owners and are used solely to identify the software's compatibility.

Wargstone does not include the original game, its disc image, assets, scripts, movies or audio. You need your own copy of the European PS2 release (SLES-54995).

The game data and remastered artwork generated on your computer are for your own use only: do not share, upload or distribute them.

Issues, pull requests or discussions containing disc images, files extracted from the game or links to pirated copies will be removed.

Follow the copyright laws of your country. Whether you may dump a game you own for personal use varies from country to country; that is your responsibility.

**In no case is piracy of any kind accepted, encouraged or condoned.**



## Licence

[MIT](LICENSE) · Copyright © 2026 SeventySixx

The MIT licence applies only to the original contributions of this project. It grants no rights over the original game, its name, artwork, text, data or code. These remain with their respective owners, including where their behaviour is reconstructed or their material is quoted.

Third-party components retain their own licences. See [THIRD_PARTY_LICENSES.md](THIRD_PARTY_LICENSES.md).

Wargstone is an unofficial project and is not affiliated with Infinite Interactive, Vicious Cycle Software, D3Publisher, Sony Interactive Entertainment or any other rights holder.


<p align="center">
  <a href="https://recomplauncher.com"><picture><source media="(prefers-color-scheme: dark)" srcset="https://recomplauncher.com/assets/press/launcher/badge-light.svg"><img alt="Get it on RecompLauncher" src="https://recomplauncher.com/assets/press/launcher/badge-dark.svg" height="48"></picture></a>
</p>