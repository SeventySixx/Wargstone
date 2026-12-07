#include "HeroProgress.hpp"

#include <algorithm>

namespace wargstone {

HeroState HeroProgress::State() const {
    HeroState state;
    state.level = level;
    state.skills = skills;
    state.base_life = base_life;
    for (const ClassSpell& spell : spells) {
        // Le voci con origine diversa da 0 (studiate dai prigionieri) costano la metà in più (0x001a0948).
        if (spell.source == 0) state.learned_spells.push_back(spell.code);
        if (spell.equipped) state.spells.push_back(spell.code);
    }
    return state;
}

int XpForLevel(const ProfessionData& profession, int level) {
    if (level > kMaxLevel) return -1;
    return level < 2 ? 0 : profession.xp[level];
}

HeroProgress NewHero(const ProfessionData& profession) {
    HeroProgress hero;
    hero.profession = profession.code;
    hero.skills = profession.start_skills;
    hero.gold = profession.start_gold;
    for (const auto& [level, code] : profession.spells) hero.spells.push_back({code, level, false, false});
    UnlockSpells(hero);
    return hero;
}

void UnlockSpells(HeroProgress& hero) {
    int equipped = 0;
    for (const ClassSpell& spell : hero.spells) equipped += spell.equipped;
    for (ClassSpell& spell : hero.spells) {
        if (spell.unlocked || spell.level > hero.level) continue;
        spell.unlocked = true;
        spell.equipped = equipped < kSpellSlots;
        equipped += spell.equipped;
    }
}

int LevelUp(HeroProgress& hero, const ProfessionData& profession) {
    int gained = 0;
    while (hero.level < kMaxLevel) {
        const int needed = XpForLevel(profession, hero.level + 1);
        if (needed <= 0 || hero.xp < needed) break;
        ++hero.level;
        hero.skill_points += kSkillPointsPerLevel;
        ++gained;
    }
    if (gained) UnlockSpells(hero);
    return gained;
}

int SkillCap(int level, int cost) { return (level + 1) * (5 - cost); }

bool RaiseSkill(HeroProgress& hero, const ProfessionData& profession, int skill) {
    if (skill < 0 || skill >= static_cast<int>(hero.skills.size())) return false;
    const int cost = profession.skill_cost[skill];
    if (cost > hero.skill_points || hero.skills[skill] >= SkillCap(hero.level, cost)) return false;
    ++hero.skills[skill];
    hero.skill_points -= cost;
    return true;
}

int TemplePrice(int value) { return (value - 1) * 50 + 500; }

int TemplePurchasesLeft(const HeroProgress& hero) { return hero.level * 2 - hero.skill_purchases; }

bool BuySkill(HeroProgress& hero, const ProfessionData& profession, int skill) {
    if (skill < 0 || skill >= static_cast<int>(hero.skills.size())) return false;
    const int price = TemplePrice(hero.skills[skill]);
    if (hero.gold < price || hero.skills[skill] >= SkillCap(hero.level, profession.skill_cost[skill]) ||
        TemplePurchasesLeft(hero) < 1) {
        return false;
    }
    hero.gold -= price;
    ++hero.skills[skill];
    ++hero.skill_purchases;
    return true;
}

int TrainingOpponentLevel(int monster_base_level, int mount_level) { return monster_base_level + mount_level; }

int TrainingTurnSeconds(int mount_level) { return std::max(17 - mount_level, 3); }

}  // namespace wargstone
