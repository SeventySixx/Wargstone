#include "GameData.hpp"

#include <algorithm>
#include <cstdlib>

#include "BinaryXml.hpp"

namespace wargstone {

namespace {

constexpr const char* kSkillNames[7] = {"earth", "fire", "air", "water", "battle", "cunning", "morale"};

std::optional<XmlElement> Root(const std::string& path, const char* name) {
    const auto document = LoadBinaryXml(path);
    if (!document) return std::nullopt;
    const XmlElement* root = document->Child(name);
    if (!root) return std::nullopt;
    return *root;
}

int Int(const XmlElement& element, const char* key) { return std::atoi(element.Attribute(key).c_str()); }
float Real(const XmlElement& element, const char* key) {
    return static_cast<float>(std::atof(element.Attribute(key).c_str()));
}

}  // namespace

std::optional<MonsterData> LoadMonsterData(const std::string& path) {
    const auto root = Root(path, "Monster");
    if (!root) return std::nullopt;
    MonsterData data;
    data.code = root->Attribute("id");
    for (const XmlElement& e : root->children) {
        if (e.name == "Level") {
            data.min_level = Int(e, "min");
            data.max_level = Int(e, "max");
            data.base_level = std::max(Int(e, "base"), data.min_level);
            data.level_to = std::max(Int(e, "levelto"), data.max_level);
        } else if (e.name == "Skill") {
            for (int k = 0; k < 7; ++k) data.skills[k] = Int(e, kSkillNames[k]);
        } else if (e.name == "Resistance") {
            for (int k = 0; k < 4; ++k) data.resistance[k] = Int(e, kSkillNames[k]);
        } else if (e.name == "Add") {
            for (int k = 0; k < 7; ++k) data.skill_add[k] = Real(e, kSkillNames[k]);
            data.life_add = Real(e, "life");
        } else if (e.name == "Data") {
            data.life = Int(e, "life");
            data.rideable = Int(e, "mount") != 0;
            data.boss = Int(e, "boss") != 0;
        } else if (e.name == "Capture") {
            int row = 0;
            for (const XmlElement& child : e.children) {
                if (child.name == "Row" && row < 8) data.capture[row++] = child.Attribute("data");
            }
        } else if (e.name == "Reward") {
            data.min_xp = Int(e, "minxp");
            data.max_xp = Int(e, "maxxp");
            data.min_gold = Int(e, "mingold");
            data.max_gold = Int(e, "maxgold");
        } else if (e.name == "Item") {
            data.items.push_back(e.Attribute("tag"));
        } else if (e.name == "Spell") {
            data.spells.push_back(e.Attribute("tag"));
            if (Int(e, "learn") != 0) data.teaches.push_back(e.Attribute("tag"));
        } else if (e.name == "Types") {
            for (const char* key : {"type1", "type2", "type3", "type4"}) {
                if (!e.Attribute(key).empty()) data.types.push_back(e.Attribute(key));
            }
        } else if (e.name == "Mount") {
            data.mount = {Int(e, "addstat"), Int(e, "stat"), Int(e, "addperlevel"), Int(e, "addlevel"),
                          e.Attribute("spell"), Int(e, "speed")};
        }
    }
    return data;
}

std::optional<ProfessionData> LoadProfessionData(const std::string& path) {
    const auto root = Root(path, "Profession");
    if (!root) return std::nullopt;
    ProfessionData data;
    data.code = root->Attribute("id");
    if (const XmlElement* list = root->Child("Portraits")) {
        for (const XmlElement& e : list->children) {
            if (e.name == "Portrait") {
                data.portraits.push_back({e.Attribute("file"), Int(e, "sex") == 1, Int(e, "age") == 1});
            }
        }
    }
    if (const XmlElement* e = root->Child("Campaign")) data.start_city = e->Attribute("city");
    if (const XmlElement* e = root->Child("Level")) data.life_per_level = Int(*e, "life");
    static constexpr const char* kSkills[7] = {"earth", "fire", "air", "water", "battle", "cunning", "morale"};
    for (int k = 0; k < 7; ++k) {
        if (const XmlElement* e = root->Child("Start")) data.start_skills[k] = Int(*e, kSkills[k]);
        if (const XmlElement* e = root->Child("Skill")) data.skill_cost[k] = Int(*e, kSkills[k]);
    }
    if (const XmlElement* e = root->Child("Start")) data.start_gold = Int(*e, "gold");
    if (const XmlElement* e = root->Child("XP")) {
        data.xp_level_add = Int(*e, "leveladd");
        for (int level = 1; level <= 50; ++level) data.xp[level] = Int(*e, ("level" + std::to_string(level)).c_str());
    }
    if (const XmlElement* e = root->Child("Spell")) {
        for (int level = 1; level <= 50; ++level) {
            const std::string code = e->Attribute(("level" + std::to_string(level)).c_str());
            if (!code.empty()) data.spells.emplace_back(level, code);
        }
    }
    return data;
}

std::optional<ItemData> LoadItemData(const std::string& path) {
    const auto root = Root(path, "Item");
    if (!root) return std::nullopt;
    ItemData data;
    data.code = root->Attribute("id");
    if (const XmlElement* e = root->Child("Data")) data.location = e->Attribute("location");
    if (const XmlElement* e = root->Child("Script")) data.script_object = e->Attribute("object");
    return data;
}

std::optional<EffectData> LoadEffectData(const std::string& path) {
    const auto root = Root(path, "StatusEffect");
    if (!root) return std::nullopt;
    EffectData data;
    data.code = root->Attribute("id");
    if (const XmlElement* e = root->Child("Text")) {
        data.name = e->Attribute("name");
        data.description = e->Attribute("description");
    }
    if (const XmlElement* e = root->Child("Data")) {
        data.duration = Int(*e, "duration");
        data.max_stack = Int(*e, "stack");
    }
    if (const XmlElement* e = root->Child("Script")) data.script_object = e->Attribute("object");
    return data;
}

int StartingMana(int skill) {
    if (skill < 5) return 1;
    if (skill < 10) return 2;
    if (skill < 16) return 3;
    if (skill < 23) return 4;
    if (skill < 31) return 5;
    return (skill - 30) / 10 + 5;
}

void GrowMonster(Combatant& monster, const MonsterData& data, int level, bool force) {
    const int target = force ? level : std::min(level, data.level_to);
    if (target <= data.base_level) return;
    const float steps = static_cast<float>(target - data.base_level);
    for (int k = 0; k < 7; ++k) monster.skills[k] += static_cast<int>(steps * data.skill_add[k]);
    monster.level += target - data.base_level;
    monster.max_life = monster.life = monster.max_life + static_cast<int>(steps * data.life_add);
}

Combatant MakeMonster(const MonsterData& data, int level, bool force) {
    Combatant monster;
    monster.id = data.code;
    monster.skills = data.skills;
    monster.level = data.base_level;
    monster.base_resistance = data.resistance;
    monster.spells = data.spells;
    monster.types = data.types;
    monster.min_xp = data.min_xp;
    monster.max_xp = data.max_xp;
    monster.min_gold = data.min_gold;
    monster.max_gold = data.max_gold;
    monster.max_life = monster.life = data.life;
    GrowMonster(monster, data, level, force);
    return monster;
}

int MountBonus(const MountData& mount, int mount_level) {
    // Il gioco si ferma (trap) se addlevel è zero; qui in quel caso resta il solo bonus fisso.
    const int steps = mount.add_level ? mount_level / mount.add_level : 0;
    return mount.add_stat + steps * mount.add_per_level;
}

int ScaleRewardByLevel(int amount, int hero_level, int monster_level) {
    const int over = hero_level - monster_level - 2;
    if (over < 1) return amount;
    return over < 10 ? (10 - over) * amount / 10 : amount / 10;
}

int ScaleRewardByDifficulty(int amount, int difficulty) {
    if (difficulty == 0) return amount * 3 / 4;
    if (difficulty == 2) return amount * 5 / 4;
    return amount;
}

Reward GiveVictoryReward(Combatant& hero, Combatant& monster, bool won, int difficulty, int steps, cDice& dice) {
    Reward reward;
    // [Letta] 0x00208548: intero nell'intervallo, estremi compresi.
    const auto roll = [&](int low, int high) {
        if (high < low) std::swap(low, high);
        return dice.Roll(1, high - low + 1) + low - 1;
    };
    const auto scale = [&](int amount) {
        amount = ScaleRewardByLevel(amount, hero.level, monster.level);
        amount += amount * (steps * 5) / 100;
        return ScaleRewardByDifficulty(amount, difficulty);
    };
    if (won) {
        reward.gold = scale(roll(monster.min_gold, monster.max_gold));  // il gioco estrae prima l'oro
        reward.xp = scale(roll(monster.min_xp, monster.max_xp));
    }
    const auto give = [&](int gold, int xp) {
        constexpr int kCap = 99999;
        hero.gold = std::min(hero.gold + RunHooks(HookKind::ReceiveGold, gold, 0, hero, monster), kCap);
        hero.xp = std::min(hero.xp + RunHooks(HookKind::ReceiveXp, xp, 0, hero, monster), kCap);
    };
    give(reward.gold, reward.xp);
    if (won) {
        const float percent = BonusCurve(Skill(hero, 5));
        reward.bonus_gold = static_cast<int>(static_cast<float>(reward.gold) * percent / 100.0f);
        reward.bonus_xp = static_cast<int>(static_cast<float>(reward.xp) * percent / 100.0f);
        give(reward.bonus_gold, reward.bonus_xp);
    }
    return reward;
}

Combatant MakeHero(const HeroState& hero, const MountData* mount) {
    Combatant combatant;
    combatant.is_character = true;
    combatant.level = hero.level;
    combatant.skills = hero.skills;
    combatant.spells = hero.spells;
    combatant.learned_spells = hero.learned_spells;
    if (mount) combatant.skill_bonus.at(mount->stat) += MountBonus(*mount, hero.mount_level);
    return combatant;
}

void StartBattleStats(Combatant& combatant, int base_life, int life_per_level) {
    combatant.max_life = combatant.life =
        base_life + Skill(combatant, 6) * 3 / 2 + combatant.level * life_per_level;
    for (int k = 0; k < 4; ++k) {
        const int skill = Skill(combatant, k);
        combatant.max_mana[k] = BaseMaxMana(skill);
        combatant.mana[k] = StartingMana(skill);
    }
    RefreshResistance(combatant);
}

void RefreshResistance(Combatant& combatant) {
    for (int k = 0; k < 4; ++k) {
        combatant.spell_resistance[k] = std::clamp(Resistance(combatant, k, combatant.base_resistance[k]), 0, 100);
    }
}

}  // namespace wargstone
