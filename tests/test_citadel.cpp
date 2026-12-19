// The Citadel's buildings.
#include <cstdio>
#include <cstdlib>
#include <filesystem>
#include <algorithm>

#include "Citadel.hpp"
#include "RuneKeeper.hpp"

using namespace wargstone;

#define CHECK(condition) \
    do { \
        if (!(condition)) { std::printf("riga %d: %s\n", __LINE__, #condition); std::exit(1); } \
    } while (0)

int main() {
    SaveHero hero;
    hero.gold = 700;
    CHECK(Unbuilt(hero).size() == 9 && !CanBuild(hero, Building::MageTower));  // the Dungeon is missing
    CHECK(Build(hero, Building::Dungeon, false).built && hero.gold == 450);
    CHECK(!Build(hero, Building::Dungeon, false).built && hero.gold == 450);
    CHECK(CanBuild(hero, Building::MageTower) && !CanBuild(hero, Building::Forge));  // 600 > 450
    hero.gold = 5000;
    hero.runes = {"UCRA"};
    CHECK(!CanBuild(hero, Building::SiegeWorkshop));
    CHECK(Build(hero, Building::Forge, false).built && hero.runes.size() == 3 && CanBuild(hero, Building::SiegeWorkshop));
    const BuildResult statues = Build(hero, Building::Statues, true);
    CHECK(statues.award == "AKNG" && statues.title_text == "[KING_Xa]" && hero.gold == 1900);
    CHECK(Unbuilt(hero).size() == 6);
    std::printf("cittadella: tutto bene\n");
    return 0;
}
