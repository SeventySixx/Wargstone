// Game data read from the .xml files (monsters, items, status effects, professions) and construction of the fighters.
// The names are ours; cMonster and cCharacter are the original class names (RTTI).
#pragma once

#include <array>
#include <optional>
#include <string>
#include <utility>
#include <vector>

#include "BoardRewards.hpp"
#include "cDice.hpp"

namespace wargstone {

// Bonus of the mount (Mount element of the monster; cMonster +0x108..+0x114).
struct MountData {
    int add_stat = 0;
    int stat = 0;  // skill index
    int add_per_level = 0;
    int add_level = 0;
    std::string spell;
    int speed = 0;  // travel days saved (minus one)
};

// [Read] 0x0019b3e8 (reading of Assets/Monsters/*.xml); in brackets the offset in cMonster.
struct MonsterData {
    std::string code;
    int min_level = 0;                // +0xbc
    int max_level = 0;                // +0xc0
    int base_level = 0;               // +0xd4, at least min_level
    int level_to = 0;                 // +0xd8, at least max_level
    std::array<int, 7> skills{};      // +0x34: earth, fire, air, water, battle, cunning, morale
    std::array<int, 4> resistance{};  // +0x98
    std::array<float, 7> skill_add{};  // +0xdc, per level above the base one
    float life_add = 0.0f;             // +0xf8
    int life = 0;                      // +0x84
    int min_xp = 0, max_xp = 0, min_gold = 0, max_gold = 0;  // +0xc4..+0xd0
    std::vector<std::string> items;
    std::vector<std::string> spells;
    std::vector<std::string> teaches;  // spells with learn="1": can be studied from the prisoner
    std::vector<std::string> types;  // Types/type1..4, +0x138
    MountData mount;
    bool rideable = false;  // Data/mount, +0x249: once captured it becomes a mount
    bool boss = false;      // Data/boss, +0x24a: cannot be captured
    std::array<std::string, 8> capture;  // Capture/Row: the capture board (+0x148)
};

struct HeroPortrait {
    std::string file;
    bool female = false;  // sex="1"
    bool old = false;     // age="1"
};

struct ProfessionData {
    std::string code;
    std::vector<HeroPortrait> portraits;  // in file order
    std::string start_city;               // Campaign/city
    bool Female(int portrait) const {
        return portrait >= 0 && portrait < static_cast<int>(portraits.size()) &&
               portraits[static_cast<std::size_t>(portrait)].female;
    }
    int life_per_level = 0;  // Level/life, profession record +0x15c
    std::array<int, 7> start_skills{};  // Start, +0x120
    std::array<int, 7> skill_cost{};    // Skill, +0x13c: points to raise each skill by 1
    int start_gold = 0;                 // +0x158
    std::array<int, 51> xp{};           // XP/levelN, +0x50 + N*4
    int xp_level_add = 0;               // XP/leveladd, +0x11c
    std::vector<std::pair<int, std::string>> spells;  // Spell/levelN: (level, code), +0x164
};

// State of the hero that in the game comes from the save (offsets in cHero).
struct HeroState {
    int level = 0;                    // +0x54
    std::array<int, 7> skills{};      // +0x34
    int base_life = 0;                // +0x84
    std::vector<std::string> spells;  // spells in the battle slots
    std::vector<std::string> learned_spells;  // +0xd0
    int mount_level = 0;                      // mount list +0x130, entry +4
};

struct ItemData {
    std::string code;
    std::string location;
    std::string script_object;  // Lua table defined by the script
};

struct EffectData {
    std::string code;
    int duration = 0;
    int max_stack = 0;
    std::string script_object;
    std::string name, description;  // text keys
};

std::optional<MonsterData> LoadMonsterData(const std::string& path);
std::optional<ProfessionData> LoadProfessionData(const std::string& path);
std::optional<ItemData> LoadItemData(const std::string& path);
std::optional<EffectData> LoadEffectData(const std::string& path);

// [Read] 0x001a5230: starting mana, from the skill of the element.
int StartingMana(int skill);

// [Read] cMonster::vf03 (0x0019af28): the monster at the requested level. Without `force` the level does not exceed
// level_to; beyond the base level every skill and the life grow by (difference x increment), truncated.
Combatant MakeMonster(const MonsterData& data, int level, bool force = false);
// The growth alone: the differences are counted from the base level, so the changes already made to the monster stay.
void GrowMonster(Combatant& monster, const MonsterData& data, int level, bool force = false);

// [Read] cCharacter::vf05 (0x00186ca8): start-of-battle values derived from the skills, after connecting the items
// (skills go through their handlers). `base_life` is field +0x84; `life_per_level` applies only to the hero ([Read]
// cHero::vf05, 0x00189228) and comes from the profession.
void StartBattleStats(Combatant& combatant, int base_life, int life_per_level = 0);

// [Read] 0x001634e0 and 0x00186348: spell resistance = base + handlers + temporary + morale / 20, limited to 0..100.
// The game recomputes it periodically.
void RefreshResistance(Combatant& combatant);

// [Read] 0x00166268: mount bonus, added to the temporary skills before the start-of-battle values.
int MountBonus(const MountData& mount, int mount_level);

struct Reward {
    int gold = 0, xp = 0;              // the monster's reward, before the item modifiers
    int bonus_gold = 0, bonus_xp = 0;  // bonus from cunning
};

// [Read] 0x00159618: reward reduced if the hero exceeds the monster by more than two levels (by a tenth per level, down
// to a tenth).
int ScaleRewardByLevel(int amount, int hero_level, int monster_level);

// [Read] 0x001596a8: difficulty 0 = three quarters, 2 = five quarters, otherwise unchanged.
int ScaleRewardByDifficulty(int amount, int difficulty);

// [Read] 0x00159ca0 and 0x00159710: end-of-battle rewards, already added to `hero` through OnReceiveGold and
// OnReceiveXP. If the hero lost the rewards are zero. `steps` is field +0x30 of the turn object (5% more per unit;
// [Unclear] when it is non-zero).
Reward GiveVictoryReward(Combatant& hero, Combatant& monster, bool won, int difficulty, int steps, cDice& dice);

// The hero before connecting the items; `mount` may be null. Then StartBattleStats must be called.
Combatant MakeHero(const HeroState& hero, const MountData* mount = nullptr);

}  // namespace wargstone
