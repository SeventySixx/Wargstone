// The Citadel: the nine buildings, their price and what they give. Our names (in the game: table at 0x002c01b0 and
// cCityMenu). Evidence: docs/public/TECHNICAL_NOTES.md
#pragma once

#include <array>
#include <string>
#include <vector>

#include "HeroSave.hpp"

namespace wargstone {

// Index in the game and in `SaveHero::buildings` (+0x190).
enum class Building {
    Dungeon,        // capture of enemies and mounts
    MageTower,      // study of spells from prisoners
    Stable,         // training of mounts
    Forge,          // creation of items
    SiegeWorkshop,  // city siege
    Temple,         // skills in exchange for gold
    Towers,         // halves rebellions
    Vault,          // city income +50%
    Statues         // title of king or queen, morale +5
};

constexpr int kBuildings = 9;

struct BuildingInfo {
    int cost;
    int requires_building;  // -1: none
    const char* name;       // key of the text library
    const char* help;
};

// [Read] table at 0x002c01b0.
const BuildingInfo& Info(Building building);
bool IsBuilt(const SaveHero& hero, Building building);
// [Read] 0x001067d0: the buildings not built, in button order.
std::vector<Building> Unbuilt(const SaveHero& hero);
// [Read] 0x001067d0: not built, required building present, enough gold.
bool CanBuild(const SaveHero& hero, Building building);

struct BuildResult {
    bool built = false;
    // Statues: reward to add (its script gives the morale) and format of the hero's new name.
    std::string award, title_text;
};

// [Read] 0x001059c0. `female`: from the hero's portrait.
BuildResult Build(SaveHero& hero, Building building, bool female);

// [Read] 0x001059c0: beyond this number of created items the forge makes no more.
constexpr int kForgedItemLimit = 250;

}  // namespace wargstone
