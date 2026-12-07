// Esegue gli script veri (analysis/, non versionati) di tutti gli incantesimi, oggetti, compagni ed effetti, e di
// ogni mostro, per trovare funzioni del gioco non ancora fornite. Non verifica i risultati.
// Va eseguito dalla radice del progetto.
#include <cstdio>
#include <filesystem>
#include <map>
#include <string>

#include "BattleSetup.hpp"

using namespace wargstone;
namespace fs = std::filesystem;

namespace {

std::vector<std::string> Codes(const std::string& folder) {
    std::vector<std::string> codes;
    for (const auto& entry : fs::directory_iterator("analysis/pak/Assets/" + folder)) {
        if (entry.path().extension() == ".xml") codes.push_back(entry.path().stem().string());
    }
    return codes;
}

}  // namespace

int main() {
    cDice script_dice(1), grid_dice(2), chance_dice(3);
    ScriptHost scripts(script_dice);
    SpellTable spells;
    BattleSetup setup(scripts, spells);
    if (!setup.Load()) {
        std::printf("preparazione fallita\n");
        return 1;
    }
    std::map<std::string, std::string> failures;  // messaggio -> primo codice
    const auto collect = [&](const std::string& code) {
        for (const std::string& error : scripts.errors()) failures.emplace(error, code);
        scripts.ClearErrors();
    };
    // Esegue `action` in una battaglia nuova con griglia piena.
    const auto battle_with = [&](const std::string& code, const auto& action) {
        Combatant hero, monster;
        hero.index = 0;
        monster.index = 1;
        hero.is_character = true;
        monster.types = {"Undead"};
        for (Combatant* c : {&hero, &monster}) {
            c->level = 20;
            c->life = c->max_life = 100;
            c->max_mana = {30, 30, 30, 30};
            c->mana = {20, 20, 20, 20};
        }
        cGridManager grid;
        for (int x = 0; x < cGridManager::kWidth; ++x) {
            for (int y = 0; y < cGridManager::kRows; ++y) grid.set(x, y, static_cast<Gem>(1 + (x * 3 + y) % 7));
        }
        Battle battle{&grid, &grid_dice, &chance_dice, {&hero, &monster}};
        scripts.SetBattle(&battle);
        action(hero, monster);
        scripts.SetBattle(nullptr);
        collect(code);
    };
    const auto all_hooks = [](Combatant& owner, Combatant& other) {
        for (int kind = 0; kind <= static_cast<int>(HookKind::EnemyCastSpell); ++kind) {
            RunHooks(static_cast<HookKind>(kind), 5, 0, owner, other);
        }
    };

    int spell_count = 0, item_count = 0, companion_count = 0, monster_count = 0, missing = 0;
    for (const std::string& code : Codes("Spells")) {
        if (!setup.LoadSpell(code)) {
            ++missing;
            collect(code);
            continue;
        }
        ++spell_count;
        battle_with(code, [&](Combatant& hero, Combatant& monster) {
            scripts.SetInputData(0, 4);
            scripts.SetInputData(1, 4);
            scripts.ShouldAICastSpell(code, hero, monster);
            scripts.CastSpell(code, hero, monster, spells.Find(code)->cost);
        });
    }
    for (const std::string& code : Codes("Items")) {
        battle_with(code, [&](Combatant& hero, Combatant& monster) {
            if (!setup.Equip(hero, code)) ++missing;
            else ++item_count, all_hooks(hero, monster);
        });
    }
    for (const std::string& code : Codes("Companions")) {
        battle_with(code, [&](Combatant& hero, Combatant& monster) {
            if (!setup.AddCompanion(hero, code)) ++missing;
            else ++companion_count, RunHooks(HookKind::StartBattle, 0, 0, hero, monster);
        });
    }
    for (const std::string& code : Codes("StatusEffects")) {
        battle_with(code, [&](Combatant& hero, Combatant& monster) {
            const auto data = LoadEffectData("analysis/pak/Assets/StatusEffects/" + code + ".xml");
            if (!data || !scripts.AddEffect(hero, data->code)) ++missing;
            else all_hooks(hero, monster), StartTurn(hero, monster, 1);
        });
    }
    for (const std::string& code : Codes("Monsters")) {
        if (setup.Monster(code, 20)) ++monster_count;
        else ++missing;
        collect(code);
    }
    for (const auto& [error, code] : failures) std::printf("%s: %s\n", code.c_str(), error.c_str());
    std::printf("incantesimi %d, oggetti %d, compagni %d, mostri %d; non caricati %d; errori diversi %zu\n",
                spell_count, item_count, companion_count, monster_count, missing, failures.size());
    return 0;
}
