// The hero's header and sheet (`img_small_hero`, `img_large_hero`), drawn by the program.
#pragma once

#include "Graphics.hpp"
#include "menus/cSageMenu.hpp"

namespace wargstone::port {

// The chosen hero (`MenuGame::last_hero`), otherwise the first; nullptr without heroes.
const SaveHero* CurrentHero(const MenuGame& game);

void DrawHeroHeader(Graphics& graphics, const MenuGame& game, const SaveHero& hero, int x, int y);
void DrawHeroSheet(Graphics& graphics, const MenuGame& game, const SaveHero& hero, int x, int y);

}  // namespace wargstone::port
