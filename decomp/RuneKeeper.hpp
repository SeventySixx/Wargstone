// The conquest of the runes: a battle against the Keeper of the rune. Our names.
// Evidence: docs/public/TECHNICAL_NOTES.md
#pragma once

#include <optional>
#include <string>
#include <vector>

#include "BattleSetup.hpp"
#include "HeroSave.hpp"

namespace wargstone {

struct RuneSite {
    std::string rune;
    std::string guard;     // code of the keeper monster
    std::string location;  // place on the map
    int level = 0;
};
// The guarded runes of Assets/Runes/Runes.xml: bases, then modifiers, then powers, as the game keeps them.
std::vector<RuneSite> LoadRuneSites(const std::string& path);

// [Read] 0x00172e28: the "Search for Runes" entry appears if the place guards a rune, the hero has the Forge (building
// 3 of the citadel) and does not have that rune yet. The hero's level does not count.
const RuneSite* RuneToSeek(const SaveHero& hero, const std::vector<RuneSite>& sites, const std::string& location);

// [Read] 0x00166268, battle of type 8: the keeper monster at the level of the rune (even beyond its maximum), with the
// Tome (IRKT) and the Keeper's Key (IRKK) instead of its items in those positions.
std::optional<Combatant> RuneKeeper(BattleSetup& setup, const RuneSite& site);

// [Read] 0x00165bc8: when the battle is won the rune joins the hero's, if not already there. Returns true if it is new.
bool WinRune(SaveHero& hero, const std::string& rune);

}  // namespace wargstone
