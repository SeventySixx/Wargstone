#include "HeroProgress.hpp"

#include <algorithm>

namespace wargstone {

HeroState HeroProgress::State() const {
    HeroState state;
    state.level = level;
    state.skills = skills;
    state.base_life = base_life;
    for (const ClassSpell& spell : spells) {
        // Entries with a source other than 0 (studied from prisoners) cost half as much again (0x001a0948).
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

std::array<HandicapBonus, 2> Handicap(const std::array<HandicapHero, 2>& heroes) {
    std::array<HandicapBonus, 2> bonus{};
    if (!heroes[0].profession || !heroes[1].profession) return bonus;
    std::array<int, 2> power{};
    for (std::size_t side = 0; side < 2; ++side) {
        const HandicapHero& hero = heroes[side];
        for (std::size_t k = 0; k < 7; ++k) {
            power[side] += (hero.skills[k] - hero.profession->start_skills[k]) * hero.profession->skill_cost[k];
        }
        power[side] -= (hero.level - 1) * 4;
    }
    if (heroes[0].level != heroes[1].level) {
        const std::size_t weak = heroes[0].level < heroes[1].level ? 0 : 1;
        const ProfessionData& profession = *heroes[weak].profession;
        const int gap = heroes[1 - weak].level - heroes[weak].level;
        bonus[weak].life = profession.life_per_level * gap;
        for (std::size_t k = 0; k < 7; ++k) {
            const int cost = profession.skill_cost[k];
            const float share = cost == 1 ? 1.0f : cost == 2 ? 0.5f : cost == 3 ? 0.25f : 0.1f;
            bonus[weak].skills[k] += static_cast<int>(static_cast<float>(gap) * share + 0.5f);
        }
    }
    if (power[0] != power[1]) {
        const std::size_t weak = power[0] < power[1] ? 0 : 1;
        const HandicapHero& hero = heroes[weak];
        const int gap = power[1 - weak] - power[weak];
        std::array<int, 7> weight{};
        int total = 0;
        for (std::size_t k = 0; k < 7; ++k) total += weight[k] = hero.skills[k] * hero.profession->skill_cost[k];
        if (total == 0) return bonus;
        int carried = 0;  // the rest goes on to the next skill
        for (std::size_t k = 0; k < 7; ++k) {
            const int cost = hero.profession->skill_cost[k];
            if (cost == 0) continue;
            carried += static_cast<int>(static_cast<float>(weight[k]) / static_cast<float>(total) *
                                        static_cast<float>(gap));
            bonus[weak].skills[k] += carried / cost;
            carried -= cost * (carried / cost);
        }
    }
    return bonus;
}

}  // namespace wargstone
