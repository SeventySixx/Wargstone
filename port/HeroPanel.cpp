// Positions carried over from `tools/menu_screen.py` (hero_header, hero_sheet), compared with the game.
#include "HeroPanel.hpp"

#include <string>

namespace wargstone::port {

const SaveHero* CurrentHero(const MenuGame& game) {
    for (const SaveHero& hero : game.heroes) {
        if (hero.name == game.last_hero) return &hero;
    }
    return game.heroes.empty() ? nullptr : &game.heroes.front();
}

// [Read] 0x001a19e0: name, portrait, class, level, gold, experience and threshold of the next level.
void DrawHeroHeader(Graphics& graphics, const MenuGame& game, const SaveHero& hero, int x, int y) {
    const auto format = [&game](const std::string& key, int value) {
        return game.texts ? game.texts->FormatInt(key, value) : key;
    };
    graphics.Text("font_button", Utf8(hero.name), x + 10, y + 9);
    graphics.Blit("bmp_characterbg", {0, 0, 128, 128}, {x + 20.f, y + 57.f, 85, 85});
    graphics.Picture(Utf8(hero.portrait), {0, 0, 256, 256}, {x + 20.f, y + 57.f, 85, 85});
    graphics.Text("font_system", game.Text("[PROF_" + hero.profession + "_NAME]"), x + 130, y + 56);
    graphics.Text("font_system", format("[LEVEL_N]", hero.level), x + 130, y + 79);
    graphics.Blit("bmp_skin_dlgchar", {494, 269, 18, 18}, {x + 130.f, y + 107.f, 20, 20});
    graphics.Blit("bmp_skin_dlgchar", {494, 288, 18, 18}, {x + 260.f, y + 107.f, 20, 20});
    graphics.Text("font_system", std::to_string(hero.gold), x + 152, y + 102);
    graphics.Text("font_system", std::to_string(hero.xp), x + 282, y + 104);
    // [Read] cHero::vf21 (0x00189d00): threshold of the next level in the profession, up to 50.
    const auto profession = game.professions.find(hero.profession);
    if (profession != game.professions.end() && hero.level >= 0 && hero.level < 50) {
        graphics.Text("font_small_dark",
                      format("[NEXTLEVEL_N]", profession->second.xp[static_cast<std::size_t>(hero.level) + 1]),
                      x + 380, y + 124, kTextRight);
    } else if (hero.level >= 50) {  // [Read] 0x001a19e0
        graphics.Text("font_small_dark", game.Text("[HERO_LEVEL_CAP]"), x + 380, y + 124, kTextRight);
    }
}

// [Read] 0x001a20d0: the header, the seven skills, battles and victories. [Hypothesis] base values (+0x34).
void DrawHeroSheet(Graphics& graphics, const MenuGame& game, const SaveHero& hero, int x, int y) {
    DrawHeroHeader(graphics, game, hero, x, y);
    const char* const keys[] = {"EARTHMASTERY", "FIREMASTERY", "AIRMASTERY", "WATERMASTERY",
                                "BATTLE",       "CUNNING",     "MORALE"};
    const int rows[] = {157, 177, 197, 217, 242, 262, 282};
    for (int i = 0; i < 7; ++i) {
        graphics.Blit("bmp_charicons", {32.f * i, 0, 32, 32}, {x + 15.f, y + rows[i] + 4.f, 20, 20});
        graphics.Text("font_system", game.Text("[" + std::string(keys[i]) + "]"), x + 36, y + rows[i]);
        graphics.Text("font_system", std::to_string(hero.skills[static_cast<std::size_t>(i)]), x + 280, y + rows[i]);
    }
    const auto count = [&game](const std::string& key, int value) {
        return game.texts ? game.texts->FormatInt(key, value) : key;
    };
    graphics.Text("font_small_dark", count("[BATTLES_N]", hero.battles), x + 14, y + 322);
    graphics.Text("font_small_dark", count("[VICTORIES_N]", hero.wins), x + 14, y + 342);
}

}  // namespace wargstone::port
