// The "user" graphics with the lists of the screens (shop, inventory, scrolling choice, opponent), and the open
// drop-down. Positions from `tools/menu_screen.py`, which reads the game's functions.
#pragma once

#include <SDL3/SDL.h>

#include <filesystem>
#include <map>
#include <optional>
#include <string>

#include "Graphics.hpp"
#include "Pointer.hpp"
#include "menus/cSageMenu.hpp"

namespace wargstone::port {

// Item icons (code -> index in Items.png).
using ItemIcons = std::map<std::string, int>;
// Code -> icon (`<Graphics icon>`), for all the files of a folder (items, effects).
ItemIcons LoadIcons(const std::filesystem::path& folder);
// The path of a monster's portrait (`<Portrait file>`).
std::string MonsterPortrait(const std::filesystem::path& assets, const std::string& code);
std::string CompanionPortrait(const std::filesystem::path& assets, const std::string& code);

// Draws `tag` with the screen's data; false if it is not one of the lists.
bool DrawList(Graphics& graphics, const std::string& tag, const SDL_FRect& area, cSageMenu& menu,
              const MenuGame& game, const ItemIcons& icons);

// The screen's scrollbar `sbar_list`, if in view.
void DrawScrollbar(Graphics& graphics, cSageMenu& menu);

// Up and down in the list screens, where the files do not state the neighbours: focus to the next row, with scrolling
// (`vf18` of the bar, id 50). False if the screen is not a list. [Hypothesis] the cursor's behaviour.
bool MoveInList(cSageMenu& menu, int direction);

// The scrollbar of the screen's list, if in view.
std::optional<ScrollBar> FindScrollbar(cSageMenu& menu);

// Port (mouse): brings row `first` to the top of the list, within its limits. True if the list has moved.
bool ScrollTo(cSageMenu& menu, int first);

// Port (mouse wheel): moves the rows of a list under the pointer by `direction`, leaving the focus on its place on the
// screen. False if the screen has no list in view.
bool ScrollList(cSageMenu& menu, int direction);

// "More info": the description of the focused entry in Inventory, Shop, Tavern or in the Citadel choices. False if the
// screen has no entries to describe. [Hypothesis] the box is ours.
bool DrawInfo(Graphics& graphics, cSageMenu& menu, const MenuGame& game);

// The drop-down open under the widget: entries with the pointed one highlighted. [Hypothesis] the look is ours.
void DrawDropList(Graphics& graphics, const cMenu& layout, const Widget& widget, int chosen);

}  // namespace wargstone::port
