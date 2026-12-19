// Plays a battle in text mode with the reconstructed code only (data from analysis/, not versioned). Usage: play_battle
// [--auto] [--quiet] [--seed N] [--monster MSCO] [--level 30]
// To be run from the project root. Without --auto the hero is commanded from the keyboard; --auto lets the game choose
// for the hero too.
#include <cstdio>
#include <filesystem>
#include <iostream>
#include <sstream>
#include <string>

#include "QuestHost.hpp"
#include "Quests.hpp"
#include "RuneKeeper.hpp"
#include "WorldMap.hpp"
#include "HeroSave.hpp"
#include "BattleLoop.hpp"
#include "BattleSetup.hpp"

using namespace wargstone;

namespace {

char Symbol(Gem gem) {
    switch (gem) {
        case Gem::Earth: return 'G';
        case Gem::Fire: return 'R';
        case Gem::Air: return 'Y';
        case Gem::Water: return 'B';
        case Gem::Skull: return 'S';
        case Gem::Star: return '*';
        case Gem::Gold: return 'O';
        case Gem::RedSkull: return 'X';
        default: break;
    }
    if (IsWildcard(gem)) return static_cast<char>('2' + (static_cast<int>(gem) - static_cast<int>(Gem::WildcardX2)));
    return '.';
}

std::string CostText(const std::array<int, 4>& cost) {
    const char* names[4] = {"earth", "fire", "air", "water"};
    std::string text;
    for (int k = 0; k < 4; ++k) {
        if (cost[k]) text += (text.empty() ? "" : ", ") + std::to_string(cost[k]) + " " + names[k];
    }
    return text;
}

void Show(BattleLoop& loop, const Combatant& hero, const Combatant& monster, const SpellTable& spells,
          const TextLibrary& texts) {
    std::printf("\nrow / column\n     1 2 3 4 5 6 7 8\n");
    for (int y = 1; y < cGridManager::kRows; ++y) {
        std::printf("  %d  ", y);
        for (int x = 0; x < cGridManager::kWidth; ++x) std::printf("%c ", Symbol(loop.grid().at(x, y)));
        std::printf("\n");
    }
    for (const Combatant* c : {&hero, &monster}) {
        std::printf("%-7s life %3d/%d  earth %2d  fire %2d  air %2d  water %2d", c == &hero ? "Hero" : "Monster",
                    c->life, c->max_life, c->mana[0], c->mana[1], c->mana[2], c->mana[3]);
        for (const ActiveEffect& effect : c->effects) std::printf("  %s:%d", effect.code.c_str(), effect.duration);
        std::printf("\n");
    }
    for (std::size_t s = 0; s < hero.spells.size(); ++s) {
        const Spell* spell = spells.Find(hero.spells[s]);
        if (!spell) continue;
        const char* target = spell->input == SpellInput::Grid     ? " (row column)"
                             : spell->input == SpellInput::Row    ? " (row)"
                             : spell->input == SpellInput::Column ? " (column)"
                                                                  : "";
        // Without texts Get returns the key: in that case only the code remains.
        const std::string key = "[SPELL_" + spell->code + "_NAME]", found = texts.Get(key);
        const std::string name = found == key ? spell->code : spell->code + " " + found;
        std::printf("  m %zu  %s%s: %s%s%s\n", s + 1, name.c_str(), target,
                    CostText(SpellCost(hero, *spell)).c_str(), loop.CanCast(static_cast<int>(s)) ? "  [ready]" : "",
                    hero.spell_cooldown[s] > 0 ? "  [cooling down]" : "");
    }
}

// "row column d" (d = l, r, u, d for left, right, up, down) or "m N [row] [column]".
bool Parse(const std::string& line, const Combatant& hero, const SpellTable& spells, Action& action) {
    std::istringstream in(line);
    std::string first;
    if (!(in >> first)) return false;
    if (first == "m") {
        int number = 0;
        if (!(in >> number) || number < 1 || number > static_cast<int>(hero.spells.size())) return false;
        action.slot = number - 1;
        const Spell* spell = spells.Find(hero.spells[action.slot]);
        if (!spell) return false;
        if (spell->input == SpellInput::None) return true;
        if (spell->input != SpellInput::Grid) return static_cast<bool>(in >> action.input0);
        // The scripts receive (column, row).
        return static_cast<bool>(in >> action.input1 >> action.input0);
    }
    std::string direction;
    std::istringstream number(first);
    if (!(number >> action.y1) || !(in >> action.x1 >> direction)) return false;
    action.x2 = action.x1 + (direction == "r" ? 1 : direction == "l" ? -1 : 0);
    action.y2 = action.y1 + (direction == "d" ? 1 : direction == "u" ? -1 : 0);
    return action.x2 != action.x1 || action.y2 != action.y1;
}

// The hints of the lessons, collected from the TUTORIAL_* functions of the script.
void ShowAdvice(ScriptHost& scripts) {
    for (const std::string& call : scripts.tutorial_calls()) {
        int x1 = 0, y1 = 0, x2 = 0, y2 = 0, used = 0;
        if (std::sscanf(call.c_str(), "TUTORIAL_OPPTUTE_SWAP %d,%d,%d,%d,%n", &x1, &y1, &x2, &y2, &used) == 4) {
            const std::string text = call.substr(used, call.rfind(',', call.rfind(',') - 1) - used);
            std::printf("lesson: swap (%d,%d) with (%d,%d). %s\n", y1, x1, y2, x2, text.c_str());
        } else {
            std::printf("lesson: %s\n", call.c_str());
        }
    }
    scripts.ClearTutorialCalls();
}

}  // namespace

int main(int argc, char** argv) {
    bool automatic = false, quiet = false;
    unsigned seed = 1;
    std::string monster_code = "MSCO";
    int level = 30;
    std::string save_path;
    bool train = false;
    std::string keeper_location, siege_city, quest_code;
    int quest_battle = 0;
    bool scale = false;
    for (int a = 1; a < argc; ++a) {
        const std::string option = argv[a];
        if (option == "--auto") automatic = true;
        else if (option == "--quiet") quiet = true;
        else if (option == "--seed" && a + 1 < argc) seed = static_cast<unsigned>(std::stoul(argv[++a]));
        else if (option == "--monster" && a + 1 < argc) monster_code = argv[++a];
        else if (option == "--level" && a + 1 < argc) level = std::stoi(argv[++a]);
        else if (option == "--save" && a + 1 < argc) save_path = argv[++a];
        else if (option == "--keeper" && a + 1 < argc) keeper_location = argv[++a];  // Keeper of the runes of the place
        else if (option == "--siege" && a + 1 < argc) siege_city = argv[++a];  // siege of the city
        else if (option == "--quest" && a + 1 < argc) quest_code = argv[++a];  // battle of a quest
        else if (option == "--battle" && a + 1 < argc) quest_battle = std::stoi(argv[++a]);
        else if (option == "--scale") scale = true;  // the monster rises to the hero's level
        else if (option == "--train") train = true;  // training of the mount (without the time limit)
        else {
            std::printf("unknown option: %s\n", option.c_str());
            return 2;
        }
    }
    cDice script_dice(seed + 4);
    ScriptHost scripts(script_dice);
    SpellTable spells;
    BattleSetup setup(scripts, spells);
    if (!setup.Load()) {
        std::printf("game data not found (analysis/pak, analysis/lua_src): run from the project root\n");
        return 2;
    }
    TextLibrary texts;
    std::error_code ignored;
    for (const auto& entry : std::filesystem::recursive_directory_iterator("analysis/pak/Italian", ignored)) {
        if (entry.path().extension() == ".xml") texts.Load(entry.path().string());
    }
    scripts.SetTexts(&texts);
    // Test hero: level 30 knight on a level 4 wolf.
    HeroSetup knight;
    knight.state.level = 30;
    knight.state.skills = {11, 10, 10, 9, 19, 12, 18};
    knight.state.base_life = 50;
    knight.state.mount_level = 4;
    knight.state.spells = {"STHR", "SDIV", "SSTU", "STRM", "SFAV", "SCHG"};  // SHWL comes from the wolf
    knight.state.learned_spells = knight.state.spells;
    knight.profession = "PKNI";
    knight.mount = "MWLF";
    knight.items = {"IMSH", "ILEA", "IEBW", "IIMH"};
    knight.companions = {"NDKH", "NSER", "NKHA"};
    std::optional<SaveHero> loaded;
    if (!save_path.empty()) {  // the first hero of the save in place of the test one
        const auto records = ReadSaveRecords(save_path);
        const auto saved = records && !records->empty() ? ParseHero(records->front()) : std::nullopt;
        if (!saved) {
            std::printf("save not read: %s\n", save_path.c_str());
            return 2;
        }
        knight = saved->Setup();
        loaded = saved;
    }
    auto hero = setup.Hero(knight);
    const int start_xp = hero ? hero->xp : 0;
    if (train) {
        const auto mount = LoadMonsterData("analysis/pak/Assets/Monsters/" + knight.mount + ".xml");
        if (!mount) {
            std::printf("no mount to train\n");
            return 2;
        }
        monster_code = knight.mount;
        level = TrainingOpponentLevel(mount->base_level, knight.state.mount_level);
        std::printf("training: %s of level %d, %d seconds per turn\n", monster_code.c_str(), level,
                    TrainingTurnSeconds(knight.state.mount_level));
    }
    std::optional<Combatant> monster;
    std::string prize;
    bool lesson = false;
    if (!quest_code.empty()) {
        const auto quest = LoadQuestData("analysis/pak/Assets/Quests/" + quest_code + ".xml");
        if (!quest || quest_battle < 0 || quest_battle >= static_cast<int>(quest->battles.size()) || !hero) {
            std::printf("no battle %d in quest %s\n", quest_battle, quest_code.c_str());
            return 2;
        }
        const QuestBattle& battle = quest->battles[quest_battle];
        monster = QuestOpponent(setup, battle, hero->level, scale);
        monster_code = battle.monster;
        if (monster) {
            std::printf("Quest %s: %s (%s) of level %d, life %d\n", quest_code.c_str(),
                        texts.Get(battle.name_tag.empty() ? "[MONSTER_" + battle.monster + "_NAME]" : battle.name_tag).c_str(),
                        battle.monster.c_str(), monster->level, monster->life);
        }
        // The initial lessons: the quest's script itself states the functions to call.
        if (quest_code == "Q0T1" || quest_code == "Q0T2") {
            const std::string source = "analysis/lua_src/Assets/Quests/" + quest_code + ".lua";
            SaveHero student = loaded.value_or(SaveHero{});
            QuestContext context;
            context.script_dir = "analysis/lua_src/Assets";
            QuestHost host(student, context);
            if (host.Load(quest_code, source)) host.Callback("CallbackConvA");
            if (!host.requests().empty() && scripts.LoadFile(quest_code, source)) {
                scripts.SetTutorialActive(true);
                scripts.SetBattleScript(host.requests().back().script);
                lesson = true;
            }
        }
    } else if (!keeper_location.empty()) {
        const auto sites = LoadRuneSites("analysis/pak/Assets/Runes/Runes.xml");
        for (const RuneSite& site : sites) {
            if (site.location != keeper_location) continue;
            monster = RuneKeeper(setup, site);
            prize = site.rune;
            monster_code = site.guard;
            std::printf("Keeper of rune %s: %s of level %d\n", site.rune.c_str(), site.guard.c_str(), site.level);
        }
        if (prize.empty()) {
            std::printf("no rune in %s. Guarded runes:\n", keeper_location.c_str());
            for (const RuneSite& site : sites) {
                std::printf("  %s  %s  %s level %d\n", site.location.c_str(), site.rune.c_str(), site.guard.c_str(),
                            site.level);
            }
            return 2;
        }
    } else if (!siege_city.empty()) {
        monster = CityDefenders(setup, LoadWorldMap("analysis/pak/Assets"), siege_city);
        monster_code = "MCIT";
        if (!monster) {
            std::printf("no city %s\n", siege_city.c_str());
            return 2;
        }
        std::printf("Siege of %s: level %d, life %d\n", siege_city.c_str(), monster->level, monster->life);
    } else {
        monster = setup.Monster(monster_code, level, train);
    }
    if (!hero || !monster) {
        std::printf("fighter not prepared\n");
        return 2;
    }

    BattleLoop loop(scripts, spells, *hero, *monster, seed);
    if (!quiet) loop.SetLog([](const std::string& text) { std::printf("%s\n", text.c_str()); });
    loop.Start();
    int moves = 0;
    while (!loop.Over() && moves < 2000) {
        Action action;
        if (automatic || loop.Current() == 1) {
            action = loop.Suggest();
        } else {
            if (lesson) ShowAdvice(scripts);
            Show(loop, *hero, *monster, spells, texts);
            std::printf("move (row column l|r|u|d, m N [row] [column], ? hint, q quits): ");
            std::fflush(stdout);
            std::string line;
            if (!std::getline(std::cin, line) || line == "q") break;
            if (line == "?") {
                const Action hint = loop.Suggest();
                if (hint.slot >= 0) std::printf("suggested: m %d\n", hint.slot + 1);
                else std::printf("suggested: (%d,%d) with (%d,%d)\n", hint.y1, hint.x1, hint.y2, hint.x2);
                continue;
            }
            if (!Parse(line, *hero, spells, action)) {
                std::printf("command not understood\n");
                continue;
            }
        }
        if (!loop.Play(action)) {
            std::printf("move not allowed\n");
            if (automatic || loop.Current() == 1) break;
            continue;
        }
        ++moves;
    }
    if (!prize.empty() && loop.Over() && hero->life > 0) std::printf("rune obtained: %s\n", prize.c_str());
    for (const std::string& error : scripts.errors()) std::printf("script error: %s\n", error.c_str());
    const char* result = !loop.Over() ? "interrupted" : hero->life > 0 ? "the hero wins" : "the monster wins";
    std::printf("%s after %d moves (life: hero %d, monster %d)\n", result, moves, hero->life, monster->life);
    if (loop.Over()) {
        const Reward& reward = loop.reward();
        std::printf("collected in battle: %d gold, %d experience; prize: %d gold and %d experience, cunning bonus %d and %d\n",
                    loop.battle_gold(), loop.battle_xp(), reward.gold, reward.xp, reward.bonus_gold, reward.bonus_xp);
        if (loaded) {  // the save is not rewritten
            const auto profession = LoadProfessionData("analysis/pak/Assets/Professions/" + loaded->profession + ".xml");
            loaded->xp = std::min(loaded->xp + hero->xp - start_xp, 99999);
            if (profession && loaded->LevelUp(*profession)) {
                std::printf("level up: now %d, %d skill points to spend\n", loaded->level, loaded->skill_points);
            } else if (profession) {
                std::printf("experience %d, %d needed for the next level\n", loaded->xp,
                            XpForLevel(*profession, loaded->level + 1));
            }
        }
    }
    return scripts.errors().empty() && (loop.Over() || !automatic) ? 0 : 1;
}
