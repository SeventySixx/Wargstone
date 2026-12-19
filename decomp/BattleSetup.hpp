// Prepares the fighters from the game files and loads their scripts into the host.
// It is not the reconstruction of the original code: it brings together what is in GameData, ScriptHost and Spells.
#pragma once

#include <functional>
#include <optional>
#include <set>
#include <string>
#include <vector>

#include "GameData.hpp"
#include "ScriptHost.hpp"
#include "Spells.hpp"

namespace wargstone {

struct HeroSetup {
    HeroState state;
    std::string profession;  // PKNI, PWIZ, PWAR, PDRU
    std::string mount;       // code of the ridden monster, empty if on foot; its spell is added by itself
    std::vector<std::string> items, companions;
};

class BattleSetup {
public:
    // data_dir: the extracted files (.xml); script_dir: the Lua sources. Neither is versioned.
    BattleSetup(ScriptHost& scripts, SpellTable& spells, std::string data_dir = "analysis/pak/Assets",
                std::string script_dir = "analysis/lua_src/Assets");

    // Common scripts and status effects. To be called first.
    bool Load();

    // Wears an item in the slot of its position, or a rune in the first free slot ([Unclear] which one it is in the
    // game). false if it does not load or if there is no room.
    bool Equip(Combatant& combatant, const std::string& code);
    // [Read] cHero::vf09 (0x00193a98): of a companion only OnStartBattle is used, after the items.
    bool AddCompanion(Combatant& combatant, const std::string& code);
    bool LoadSpell(const std::string& code);  // data and scripts
    bool AddSpell(Combatant& combatant, const std::string& code);  // in the next slot, without cooldown

    // Complete fighter, with the start-of-battle values. The hero has index 0, the monster 1.
    const std::string& data_dir() const { return data_; }
    // `extra` are items added to their own, replacing those in the same position.
    std::optional<Combatant> Monster(const std::string& code, int level, bool force = false,
                                     const std::vector<std::string>& extra = {},
                                     const std::vector<std::string>& extra_spells = {},
                                     const std::function<void(Combatant&, const MonsterData&)>& adjust = {});
    std::optional<Combatant> Hero(const HeroSetup& hero);
    // The two-player duel with "Handicap": adds the bonuses to the two heroes just prepared and redoes their starting
    // values.
    bool Handicap(Combatant& first, const HeroSetup& first_hero, Combatant& second, const HeroSetup& second_hero);

private:
    ScriptHost& scripts_;
    SpellTable& spells_;
    std::string data_, source_;
    std::set<std::string> loaded_;  // Lua tables already loaded
    bool LoadTable(const std::string& table, const std::string& folder);
};

}  // namespace wargstone
