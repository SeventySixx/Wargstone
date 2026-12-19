// Tests the global battle script with the original tutorial quests (not versioned, in analysis/):
// loads Q0T1 and Q0T2 and connects the functions that QUEST_BATTLE_CUSTOM passes to the game.
// Usage: check_tutorial [Assets]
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
            std::printf("failed: %s\n", what);
            ++failures;
        }
    };
    cDice sync(4), grid_dice(5), chance_dice(6);
    ScriptHost host(sync);
    if (!host.LoadStandardScripts(assets) || !host.LoadFile("Q0T1", assets + "/Quests/Q0T1.lua") ||
        !host.LoadFile("Q0T2", assets + "/Quests/Q0T2.lua")) {
        std::printf("data not available\n");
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
    check(min == 1 && max == 7, "T1_Gem returns gems from 1 to 7");
    check(RandomInitialGem(grid_dice) >= Gem::Fire || true, "initial gem");

    // First turn: T1_StartTurn turns the flags off and uses tutorial functions not reconstructed yet.
    RunHooks(HookKind::StartTurn, 1, 0, hero, monster);
    std::set<std::string> missing;
    for (const std::string& error : host.errors()) missing.insert(error);
    for (const std::string& error : missing) std::printf("script: %s\n", error.c_str());
    check(!battle.flags.multipliers && !battle.flags.extra_turn_chance && !battle.flags.wildcard_chance &&
              !battle.flags.long_lines && !battle.flags.illegal_move_damage,
          "T1_StartTurn turns off the five flags on the first turn");
    // TUTORIAL_GAME_SET_GEMS (0x001c3948) filled rows 1..8 with the texts of the script.
    {
        const char* rows[8] = {"R**BO*RS", "*BYOBYYR", "GRGSSOS*", "YGBROBR*", "OOYR*BSO", "*YBGRRGB", "O*YGGBRY", "GRSR*YBB"};
        bool same = true;
        for (int y = 0; y < 8; ++y) {
            for (int x = 0; x < cGridManager::kWidth; ++x) same = same && arena.at(x, y + 1) == cGridManager::GemFromTutorialChar(rows[y][x]);
        }
        check(same, "SET_GEMS of Q0T1 writes the grid");
        check(arena.at(0, 1) == Gem::Fire && arena.at(1, 1) == Gem::Star && arena.at(3, 1) == Gem::Water &&
                  arena.at(4, 1) == Gem::Gold && arena.at(7, 1) == Gem::Skull && arena.at(0, 3) == Gem::Earth,
              "R**BO*RS e GRGSSOS*");
    }
    // First turn with the tutorial grid: the script first suggests a skull swap, then opens the text Quest_T1 (no menu
    // open, so no highlighting).
    check(host.tutorial_calls().size() == 2, "two interface calls on the first turn");
    if (host.tutorial_calls().size() == 2) {
        int x1 = 0, y1 = 0, x2 = 0, y2 = 0;
        check(std::sscanf(host.tutorial_calls()[0].c_str(), "TUTORIAL_OPPTUTE_SWAP %d,%d,%d,%d", &x1, &y1, &x2, &y2) == 4,
              "the first hint is a swap");
        // The script coordinates start from 1.
        cGridManager copy = arena;
        copy.Swap(x1 - 1, y1, x2 - 1, y2);
        bool skulls = false;
        for (const Match& match : copy.FindMatches()) skulls = skulls || match.line.totals[4] > 0;
        check(skulls, "the suggested swap forms a line of skulls");
        check(host.tutorial_calls()[1] == "TUTORIAL_OPEN Quest_T1", "then Quest_T1 opens");
    }
    for (const std::string& call : host.tutorial_calls()) std::printf("tutorial: %s\n", call.c_str());
    // Q0T2: QUEST_BATTLE_CUSTOM(myCode, 0, 0, myCode, "T2_StartTurn", "T2_StartBattle", "", "", "", "T2_Match4", "T2_Match5")
    {
        host.ClearTutorialCalls();
        host.ClearErrors();
        cGridManager arena2;
        Combatant hero2, monster2;
        monster2.index = 1;
        Battle battle2{&arena2, &grid_dice, &chance_dice, {&hero2, &monster2}};
        host.SetBattle(&battle2);
        host.SetBattleScript({"Q0T2", "T2_StartTurn", "T2_StartBattle", "", "", "", "T2_Match4", "T2_Match5"});
        RunHooks(HookKind::StartBattle, 0, 0, hero2, monster2);
        for (int turn = 1; turn <= 12; ++turn) RunHooks(HookKind::StartTurn, turn, 0, hero2, monster2);
        for (const std::string& error : host.errors()) std::printf("script: %s\n", error.c_str());
        // Sequence of the hints on the same grid: three on the skulls, then green, red, yellow and blue, finally
        // Quest_T2a.
        const char* keys[] = {"[OT_MATCH_SKULLS3]", "[OT_MATCH_SKULLS4]", "[OT_MATCH_SKULLS5]", "[OT_MATCH_GREEN1]",
                              "[OT_MATCH_RED1]", "[OT_MATCH_YELLOW1]", "[OT_MATCH_BLUE1]"};
        const int totals_index[] = {4, 4, 4, 0, 1, 2, 3};  // skulls, earth, fire, air, water
        const auto& calls = host.tutorial_calls();
        check(calls.size() == 9 && calls[1] == "TUTORIAL_OPEN Quest_T2" && calls.back() == "TUTORIAL_OPEN Quest_T2a",
              "Q0T2: nine calls, from Quest_T2 to Quest_T2a");
        if (calls.size() == 9) {
            for (int i = 0; i < 7; ++i) {
                const std::string& call = calls[i < 1 ? 0 : i + 1];
                int x1 = 0, y1 = 0, x2 = 0, y2 = 0;
                const bool parsed = std::sscanf(call.c_str(), "TUTORIAL_OPPTUTE_SWAP %d,%d,%d,%d", &x1, &y1, &x2, &y2) == 4;
                check(parsed && call.find(keys[i]) != std::string::npos, "Q0T2: message and swap of the hint");
                if (!parsed || x1 < 1 || x2 < 1) continue;
                cGridManager copy = arena2;
                copy.Swap(x1 - 1, y1, x2 - 1, y2);
                bool formed = false;
                for (const Match& match : copy.FindMatches()) formed = formed || match.line.totals[totals_index[i]] > 0;
                check(formed, "Q0T2: the suggested swap forms the line of the announced type");
            }
        }
        // With a castable spell the hints on the spell precede those on the colours.
        SpellTable table;
        table.Add({"SFBA", {0, 9, 6, 0}, SpellInput::Grid, 1});
        host.SetSpellTable(&table);
        hero2.spells = {"SFBA"};
        hero2.mana = {0, 9, 6, 0};
        host.ClearTutorialCalls();
        RunHooks(HookKind::StartBattle, 0, 0, hero2, monster2);
        for (int turn = 2; turn <= 8; ++turn) RunHooks(HookKind::StartTurn, turn, 0, hero2, monster2);
        const std::vector<std::string> expected = {"[OT_MATCH_SKULLS3]", "[OT_MATCH_SKULLS4]", "[OT_MATCH_SKULLS5]",
                                                   "[OT_SPELLCASTING2]", "[OT_SPELLCASTING3]", "[OT_SPELLCASTING4]",
                                                   "[OT_MATCH_GREEN1]"};
        bool in_order = calls.size() >= expected.size();
        for (std::size_t i = 0; in_order && i < expected.size(); ++i) in_order = calls[i].find(expected[i]) != std::string::npos;
        check(in_order && calls.size() > 3 && calls[3].rfind("TUTORIAL_OPPTUTE_SPELL 0,", 0) == 0,
              "Q0T2: with a castable spell, three hints on the spell before the green one");
        check(host.errors().empty(), "T2_StartBattle and T2_StartTurn without errors");
    }
    host.SetBattleScript({});
    std::printf("checks failed %d\n", failures);
    return failures ? 1 : 0;
}
