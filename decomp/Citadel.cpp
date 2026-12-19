#include "Citadel.hpp"

#include <algorithm>

namespace wargstone {

namespace {

constexpr std::array<BuildingInfo, kBuildings> kTable{{
    {250, -1, "[BLDBUTT_0]", "[BLDBUTT_HELP_0]"},
    {400, 0, "[BLDBUTT_1]", "[BLDBUTT_HELP_1]"},
    {500, 0, "[BLDBUTT_2]", "[BLDBUTT_HELP_2]"},
    {600, -1, "[BLDBUTT_3]", "[BLDBUTT_HELP_3]"},
    {800, 3, "[BLDBUTT_4]", "[BLDBUTT_HELP_4]"},
    {1000, -1, "[BLDBUTT_6]", "[BLDBUTT_HELP_6]"},
    {1250, -1, "[BLDBUTT_7]", "[BLDBUTT_HELP_7]"},
    {1500, -1, "[BLDBUTT_8]", "[BLDBUTT_HELP_8]"},
    {2500, -1, "[BLDBUTT_5]", "[BLDBUTT_HELP_5]"},
}};

int Index(Building building) { return static_cast<int>(building); }

}  // namespace

const BuildingInfo& Info(Building building) { return kTable[static_cast<std::size_t>(Index(building))]; }

bool IsBuilt(const SaveHero& hero, Building building) {
    return hero.buildings[static_cast<std::size_t>(Index(building))] != 0;
}

std::vector<Building> Unbuilt(const SaveHero& hero) {
    std::vector<Building> list;
    for (int i = 0; i < kBuildings; ++i) {
        const Building building = static_cast<Building>(i);
        if (!IsBuilt(hero, building)) list.push_back(building);
    }
    return list;
}

bool CanBuild(const SaveHero& hero, Building building) {
    const BuildingInfo& info = Info(building);
    return !IsBuilt(hero, building) && hero.gold >= info.cost &&
           (info.requires_building < 0 || IsBuilt(hero, static_cast<Building>(info.requires_building)));
}

BuildResult Build(SaveHero& hero, Building building, bool female) {
    BuildResult result;
    if (!CanBuild(hero, building)) return result;
    result.built = true;
    hero.buildings[static_cast<std::size_t>(Index(building))] = 1;
    hero.gold = std::max(hero.gold - Info(building).cost, 0);
    if (building == Building::Forge) {
        // [Read]: three starting runes, if they do not have them already (0x0018d598).
        for (const char* rune : {"UDAG", "UCRA", "UFIR"}) {
            if (std::find(hero.runes.begin(), hero.runes.end(), rune) == hero.runes.end()) hero.runes.push_back(rune);
        }
    }
    if (building == Building::Statues) {
        result.award = "AKNG";  // 0x00107520
        result.title_text = female ? "[KING_Xa]" : "[KING_X]";
    }
    return result;
}

}  // namespace wargstone
