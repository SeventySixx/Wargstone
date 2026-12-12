#include "BattleSetup.hpp"

#include <filesystem>

#include "HeroProgress.hpp"

namespace wargstone {

BattleSetup::BattleSetup(ScriptHost& scripts, SpellTable& spells, std::string data_dir, std::string script_dir)
    : scripts_(scripts), spells_(spells), data_(std::move(data_dir)), source_(std::move(script_dir)) {
    scripts_.SetSpellTable(&spells_);
}

bool BattleSetup::LoadTable(const std::string& table, const std::string& folder) {
    if (loaded_.count(table)) return true;
    if (!scripts_.LoadFile(table, source_ + "/" + folder + "/" + table + ".lua")) return false;
    loaded_.insert(table);
    return true;
}

bool BattleSetup::Load() {
    if (!scripts_.LoadStandardScripts(source_)) return false;
    std::error_code error;
    bool loaded = true;
    for (const auto& entry : std::filesystem::directory_iterator(data_ + "/StatusEffects", error)) {
        if (entry.path().extension() != ".xml") continue;
        const auto data = LoadEffectData(entry.path().string());
        // Il file Lua ha il nome della tabella.
        if (!data || !LoadTable(data->script_object, "StatusEffects")) loaded = false;
        else scripts_.DefineEffect(data->code, {data->script_object, data->duration, data->max_stack});
    }
    return loaded && !error;
}

bool BattleSetup::Equip(Combatant& combatant, const std::string& code) {
    // [Verificato] posizione -> casella, dalla tabella degli oggetti in memoria (record +0x14), 160 oggetti su 160.
    static constexpr const char* kLocations[4] = {"head", "body", "weapon", "misc"};
    int slot = -1;
    if (code.size() == 4 && code[0] == 'J') {  // rune: tabella JXXX e dati di Runes.xml
        if (!loaded_.count("JXXX") && !scripts_.runes().Load(data_ + "/Runes/Runes.xml")) return false;
        if (!LoadTable("JXXX", "Runes")) return false;
        for (int k = 3; k >= 0; --k) {
            if (combatant.items[k].empty()) slot = k;
        }
    } else {
        const auto data = LoadItemData(data_ + "/Items/" + code + ".xml");
        if (!data || !LoadTable(code, "Items")) return false;
        for (int k = 0; k < 4; ++k) {
            if (data->location == kLocations[k]) slot = k;
        }
    }
    if (slot < 0) return false;
    combatant.items[slot] = code;
    combatant.item_hooks[slot] = scripts_.Hooks(code);
    return true;
}

bool BattleSetup::AddCompanion(Combatant& combatant, const std::string& code) {
    if (!LoadTable(code, "Companions")) return false;
    for (Hook& hook : scripts_.Hooks(code)) {
        if (hook.kind == HookKind::StartBattle) combatant.hooks.push_back(std::move(hook));
    }
    return true;
}

bool BattleSetup::LoadSpell(const std::string& code) {
    if (!spells_.Find(code) && !spells_.LoadXmlFile(data_ + "/Spells/" + code + ".xml")) return false;
    return LoadTable(code, "Spells");
}

bool BattleSetup::AddSpell(Combatant& combatant, const std::string& code) {
    if (!LoadSpell(code)) return false;
    combatant.spells.push_back(code);
    combatant.spell_cooldown_base.push_back(spells_.Find(code)->cooldown);
    combatant.spell_cooldown.push_back(0);
    return true;
}

std::optional<Combatant> BattleSetup::Monster(const std::string& code, int level, bool force,
                                             const std::vector<std::string>& extra,
                                             const std::vector<std::string>& extra_spells,
                                             const std::function<void(Combatant&, const MonsterData&)>& adjust) {
    const auto data = LoadMonsterData(data_ + "/Monsters/" + code + ".xml");
    if (!data) return std::nullopt;
    Combatant monster = MakeMonster(*data, level, force);
    if (adjust) adjust(monster, *data);
    monster.index = 1;
    monster.spells.clear();
    for (const std::string& item : data->items) {
        if (!Equip(monster, item)) return std::nullopt;
    }
    for (const std::string& item : extra) {
        if (!Equip(monster, item)) return std::nullopt;
    }
    for (const std::string& spell : data->spells) {
        if (!AddSpell(monster, spell)) return std::nullopt;
    }
    for (const std::string& spell : extra_spells) {
        if (!AddSpell(monster, spell)) return std::nullopt;
    }
    StartBattleStats(monster, monster.max_life);
    return monster;
}

std::optional<Combatant> BattleSetup::Hero(const HeroSetup& hero) {
    const auto profession = LoadProfessionData(data_ + "/Professions/" + hero.profession + ".xml");
    if (!profession) return std::nullopt;
    std::optional<MonsterData> mount;
    if (!hero.mount.empty()) {
        mount = LoadMonsterData(data_ + "/Monsters/" + hero.mount + ".xml");
        if (!mount) return std::nullopt;
    }
    Combatant combatant = MakeHero(hero.state, mount ? &mount->mount : nullptr);
    combatant.index = 0;
    combatant.spells.clear();
    for (const std::string& item : hero.items) {
        if (!Equip(combatant, item)) return std::nullopt;
    }
    for (const std::string& companion : hero.companions) {
        if (!AddCompanion(combatant, companion)) return std::nullopt;
    }
    for (const std::string& spell : hero.state.spells) {
        if (!AddSpell(combatant, spell)) return std::nullopt;
    }
    // [Letta] 0x001636d8: l'incantesimo della cavalcatura si aggiunge in coda. [Verificato] non è tra quelli appresi
    // (nelle registrazioni), quindi costa la metà in più.
    if (mount && !mount->mount.spell.empty() && !AddSpell(combatant, mount->mount.spell)) return std::nullopt;
    StartBattleStats(combatant, hero.state.base_life, profession->life_per_level);
    return combatant;
}

bool BattleSetup::Handicap(Combatant& first, const HeroSetup& first_hero, Combatant& second,
                           const HeroSetup& second_hero) {
    const auto a = LoadProfessionData(data_ + "/Professions/" + first_hero.profession + ".xml");
    const auto b = LoadProfessionData(data_ + "/Professions/" + second_hero.profession + ".xml");
    if (!a || !b) return false;
    const auto bonus = wargstone::Handicap({HandicapHero{first_hero.state.level, first_hero.state.skills, &*a},
                                            HandicapHero{second_hero.state.level, second_hero.state.skills, &*b}});
    const auto apply = [](Combatant& combatant, const HandicapBonus& extra, const HeroSetup& hero,
                          const ProfessionData& profession) {
        for (std::size_t k = 0; k < 7; ++k) combatant.skill_bonus[k] += extra.skills[k];
        StartBattleStats(combatant, hero.state.base_life, profession.life_per_level);
        // [Letta] 0x001636d8: la vita in più (+0xa4) si somma dopo, a massima e attuale.
        combatant.max_life += extra.life;
        combatant.life += extra.life;
    };
    apply(first, bonus[0], first_hero, *a);
    apply(second, bonus[1], second_hero, *b);
    return true;
}

}  // namespace wargstone
