// Growth of the hero between one battle and the next: level, skill points and class spells.
#pragma once

#include <array>
#include <cstdint>
#include <string>
#include <vector>

#include "GameData.hpp"

namespace wargstone {

// Entry of the character's list +0xd0 (12 bytes): code, +4 in the battle slots, +5 unlocked, +6 level.
struct ClassSpell {
    std::string code;
    int level = 0;
    bool equipped = false;
    bool unlocked = false;
    std::int32_t source = 0;  // +8: 0 = class spell
};

struct HeroProgress {
    std::string profession;
    int level = 1;                 // +0x54
    int xp = 0;                    // +0x58
    int gold = 0;                  // +0x80
    int base_life = 50;            // +0x84
    int skill_points = 0;          // +0x1b4
    int skill_purchases = 0;       // +0x248: skills bought at the Temple
    std::array<int, 7> skills{};   // +0x34
    std::vector<ClassSpell> spells;  // +0xd0, all those of the class

    // The values needed to prepare the battle (BattleSetup).
    HeroState State() const;
};

constexpr int kMaxLevel = 50;
constexpr int kSkillPointsPerLevel = 4;
constexpr int kSpellSlots = 6;

// [Read] cHero::vf21 (0x00189d00): experience required for a level; -1 above 50.
int XpForLevel(const ProfessionData& profession, int level);
// [Read] 0x001888c0 and 0x00186a28: newly created hero.
HeroProgress NewHero(const ProfessionData& profession);
// [Read] 0x0018a1f8: unlocks the class spells up to the current level; they enter the slots while there are fewer than
// six.
void UnlockSpells(HeroProgress& hero);
// [Read] 0x00189d98 (from the victory screen): levels up while the experience is enough. Returns the levels gained.
int LevelUp(HeroProgress& hero, const ProfessionData& profession);
// [Read] 0x00185f08: maximum value of a skill that costs `cost` points.
int SkillCap(int level, int cost);
// [Read] cLevelUpMenu::vf11 (0x00130030) and 0x001307c8: raises a skill by 1, if the points are enough and it is not at
// the maximum.
bool RaiseSkill(HeroProgress& hero, const ProfessionData& profession, int skill);

// The Temple of the citadel: skills in exchange for gold, separate from the level points.
// [Read] cBuyStatsMenu::vf11 (0x001003b8): gold price of the skill that is worth `value`.
int TemplePrice(int value);
// [Read] 0x00100020: two purchases per level, in all.
int TemplePurchasesLeft(const HeroProgress& hero);
// [Read] 0x00100838 (when the button is active) and cBuyStatsMenu::vf11. [Hypothesis] the game uses the value with the
// modifiers (0x001868e0), here the base one.
bool BuySkill(HeroProgress& hero, const ProfessionData& profession, int skill);

// The Stable of the citadel: a mount is trained by beating the corresponding monster with timed turns; on winning it
// goes up by 1. [Read] cSelectMountMenu::vf11 (0x00142d90), 0x00166268 and 0x00165bc8 (battle of type 7).
constexpr int kMountMaxLevel = 50;
// Level of the opponent, to be built without the `levelto` limit.
int TrainingOpponentLevel(int monster_base_level, int mount_level);
// Seconds for each turn of the player (0x00184798).
int TrainingTurnSeconds(int mount_level);

// "Handicap" of the two-player duel ([Read] 0x00166268, with 0x0016ace8, 0x0016af68, 0x0016ae10).
struct HandicapHero {
    int level = 1;
    std::array<int, 7> skills{};  // those of the save
    const ProfessionData* profession = nullptr;
};
struct HandicapBonus {
    int life = 0;                // extra maximum life
    std::array<int, 7> skills{};  // temporary skills (record +0x68)
};
// To the lower level hero: for each level of difference the profession's life per level, and to each skill the
// difference divided by its cost (1: whole, 2: half, 3: a quarter, otherwise a tenth, rounded). To the hero with fewer
// points spent beyond the 4 of each level: the difference, split in proportion to their skills weighted by cost.
std::array<HandicapBonus, 2> Handicap(const std::array<HandicapHero, 2>& heroes);

}  // namespace wargstone
