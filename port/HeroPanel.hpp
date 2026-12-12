// Intestazione e scheda dell'eroe (`img_small_hero`, `img_large_hero`), disegnate dal programma.
#pragma once

#include "Graphics.hpp"
#include "menus/cSageMenu.hpp"

namespace wargstone::port {

// L'eroe scelto (`MenuGame::last_hero`), altrimenti il primo; nullptr senza eroi.
const SaveHero* CurrentHero(const MenuGame& game);

void DrawHeroHeader(Graphics& graphics, const MenuGame& game, const SaveHero& hero, int x, int y);
void DrawHeroSheet(Graphics& graphics, const MenuGame& game, const SaveHero& hero, int x, int y);

}  // namespace wargstone::port
