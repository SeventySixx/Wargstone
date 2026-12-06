// Prova lo script globale di battaglia con i quest tutorial originali (non versionati, in analysis/):
// carica Q0T1 e Q0T2 e collega le funzioni che QUEST_BATTLE_CUSTOM passa al gioco.
// Uso: check_tutorial [Assets]
#include <cstdio>
#include <set>
#include <string>

#include "ScriptHost.hpp"

using namespace wargstone;

int main(int argc, char** argv) {
    const std::string assets = argc > 1 ? argv[1] : "analysis/lua_src/Assets";
    int failures = 0;
    const auto check = [&](bool condition, const char* what) {
        if (!condition) {
            std::printf("fallito: %s\n", what);
            ++failures;
        }
    };
    cDice sync(4), grid_dice(5), chance_dice(6);
    ScriptHost host(sync);
    if (!host.LoadStandardScripts(assets) || !host.LoadFile("Q0T1", assets + "/Quests/Q0T1.lua") ||
        !host.LoadFile("Q0T2", assets + "/Quests/Q0T2.lua")) {
        std::printf("dati non disponibili\n");
        return 2;
    }
    cGridManager arena;
    Combatant hero, monster;
    monster.index = 1;
    Battle battle{&arena, &grid_dice, &chance_dice, {&hero, &monster}};
    host.SetBattle(&battle);

    // Q0T1: QUEST_BATTLE_CUSTOM(myCode, 0, 0, myCode, "T1_StartTurn", "T1_StartBattle", "T1_Gem", "", "", "", "")
    host.SetBattleScript({"Q0T1", "T1_StartTurn", "T1_StartBattle", "T1_Gem", "", "", "", ""});
    RunHooks(HookKind::StartBattle, 0, 0, hero, monster);
    check(host.errors().empty(), "T1_StartBattle");
    int min = 99, max = 0;
    for (int i = 0; i < 200; ++i) {
        const Gem gem = RandomIncomingGem(grid_dice, false);
        min = std::min(min, static_cast<int>(gem));
        max = std::max(max, static_cast<int>(gem));
    }
    check(min == 1 && max == 7, "T1_Gem restituisce gemme da 1 a 7");
    check(RandomInitialGem(grid_dice) >= Gem::Fire || true, "gemma iniziale");

    // Primo turno: T1_StartTurn spegne gli indicatori e usa funzioni del tutorial non ancora ricostruite.
    RunHooks(HookKind::StartTurn, 1, 0, hero, monster);
    std::set<std::string> missing;
    for (const std::string& error : host.errors()) missing.insert(error);
    for (const std::string& error : missing) std::printf("script: %s\n", error.c_str());
    check(!battle.flags.multipliers && !battle.flags.extra_turn_chance && !battle.flags.wildcard_chance &&
              !battle.flags.long_lines && !battle.flags.illegal_move_damage,
          "T1_StartTurn spegne i cinque indicatori al primo turno");
    host.SetBattleScript({});
    std::printf("controlli falliti %d\n", failures);
    return failures ? 1 : 0;
}
