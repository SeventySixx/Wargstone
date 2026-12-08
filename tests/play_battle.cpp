// Gioca una battaglia a testo con il solo codice ricostruito (dati da analysis/, non versionati).
// Uso: play_battle [--auto] [--quiet] [--seed N] [--monster MSCO] [--level 30]
// Va eseguito dalla radice del progetto. Senza --auto l'eroe è comandato da tastiera; --auto fa scegliere al gioco
// anche per l'eroe.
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
    const char* names[4] = {"terra", "fuoco", "aria", "acqua"};
    std::string text;
    for (int k = 0; k < 4; ++k) {
        if (cost[k]) text += (text.empty() ? "" : ", ") + std::to_string(cost[k]) + " " + names[k];
    }
    return text;
}

void Show(BattleLoop& loop, const Combatant& hero, const Combatant& monster, const SpellTable& spells,
          const TextLibrary& texts) {
    std::printf("\nriga / colonna\n     1 2 3 4 5 6 7 8\n");
    for (int y = 1; y < cGridManager::kRows; ++y) {
        std::printf("  %d  ", y);
        for (int x = 0; x < cGridManager::kWidth; ++x) std::printf("%c ", Symbol(loop.grid().at(x, y)));
        std::printf("\n");
    }
    for (const Combatant* c : {&hero, &monster}) {
        std::printf("%-6s vita %3d/%d  terra %2d  fuoco %2d  aria %2d  acqua %2d", c == &hero ? "Eroe" : "Mostro",
                    c->life, c->max_life, c->mana[0], c->mana[1], c->mana[2], c->mana[3]);
        for (const ActiveEffect& effect : c->effects) std::printf("  %s:%d", effect.code.c_str(), effect.duration);
        std::printf("\n");
    }
    for (std::size_t s = 0; s < hero.spells.size(); ++s) {
        const Spell* spell = spells.Find(hero.spells[s]);
        if (!spell) continue;
        const char* target = spell->input == SpellInput::Grid     ? " (riga colonna)"
                             : spell->input == SpellInput::Row    ? " (riga)"
                             : spell->input == SpellInput::Column ? " (colonna)"
                                                                  : "";
        // Senza testi Get restituisce la chiave: in quel caso resta il solo codice.
        const std::string key = "[SPELL_" + spell->code + "_NAME]", found = texts.Get(key);
        const std::string name = found == key ? spell->code : spell->code + " " + found;
        std::printf("  m %zu  %s%s: %s%s%s\n", s + 1, name.c_str(), target,
                    CostText(SpellCost(hero, *spell)).c_str(), loop.CanCast(static_cast<int>(s)) ? "  [pronta]" : "",
                    hero.spell_cooldown[s] > 0 ? "  [in attesa]" : "");
    }
}

// "riga colonna d" (d = s, d, a, g per sinistra, destra, alto, giù) oppure "m N [riga] [colonna]".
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
        // Gli script ricevono (colonna, riga).
        return static_cast<bool>(in >> action.input1 >> action.input0);
    }
    std::string direction;
    std::istringstream number(first);
    if (!(number >> action.y1) || !(in >> action.x1 >> direction)) return false;
    action.x2 = action.x1 + (direction == "d" ? 1 : direction == "s" ? -1 : 0);
    action.y2 = action.y1 + (direction == "g" ? 1 : direction == "a" ? -1 : 0);
    return action.x2 != action.x1 || action.y2 != action.y1;
}

// I suggerimenti delle lezioni, raccolti dalle funzioni TUTORIAL_* dello script.
void ShowAdvice(ScriptHost& scripts) {
    for (const std::string& call : scripts.tutorial_calls()) {
        int x1 = 0, y1 = 0, x2 = 0, y2 = 0, used = 0;
        if (std::sscanf(call.c_str(), "TUTORIAL_OPPTUTE_SWAP %d,%d,%d,%d,%n", &x1, &y1, &x2, &y2, &used) == 4) {
            const std::string text = call.substr(used, call.rfind(',', call.rfind(',') - 1) - used);
            std::printf("lezione: scambia (%d,%d) con (%d,%d). %s\n", y1, x1, y2, x2, text.c_str());
        } else {
            std::printf("lezione: %s\n", call.c_str());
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
        else if (option == "--keeper" && a + 1 < argc) keeper_location = argv[++a];  // Custode delle rune del luogo
        else if (option == "--siege" && a + 1 < argc) siege_city = argv[++a];  // assedio della città
        else if (option == "--quest" && a + 1 < argc) quest_code = argv[++a];  // battaglia di una missione
        else if (option == "--battle" && a + 1 < argc) quest_battle = std::stoi(argv[++a]);
        else if (option == "--scale") scale = true;  // il mostro sale al livello dell'eroe
        else if (option == "--train") train = true;  // addestramento della cavalcatura (senza il limite di tempo)
        else {
            std::printf("opzione sconosciuta: %s\n", option.c_str());
            return 2;
        }
    }
    cDice script_dice(seed + 4);
    ScriptHost scripts(script_dice);
    SpellTable spells;
    BattleSetup setup(scripts, spells);
    if (!setup.Load()) {
        std::printf("dati di gioco non trovati (analysis/pak, analysis/lua_src): eseguire dalla radice del progetto\n");
        return 2;
    }
    TextLibrary texts;
    std::error_code ignored;
    for (const auto& entry : std::filesystem::recursive_directory_iterator("analysis/pak/Italian", ignored)) {
        if (entry.path().extension() == ".xml") texts.Load(entry.path().string());
    }
    scripts.SetTexts(&texts);
    // Eroe di prova: cavaliere di livello 30 su un lupo di livello 4.
    HeroSetup knight;
    knight.state.level = 30;
    knight.state.skills = {11, 10, 10, 9, 19, 12, 18};
    knight.state.base_life = 50;
    knight.state.mount_level = 4;
    knight.state.spells = {"STHR", "SDIV", "SSTU", "STRM", "SFAV", "SCHG"};  // SHWL arriva dal lupo
    knight.state.learned_spells = knight.state.spells;
    knight.profession = "PKNI";
    knight.mount = "MWLF";
    knight.items = {"IMSH", "ILEA", "IEBW", "IIMH"};
    knight.companions = {"NDKH", "NSER", "NKHA"};
    std::optional<SaveHero> loaded;
    if (!save_path.empty()) {  // il primo eroe del salvataggio al posto di quello di prova
        const auto records = ReadSaveRecords(save_path);
        const auto saved = records && !records->empty() ? ParseHero(records->front()) : std::nullopt;
        if (!saved) {
            std::printf("salvataggio non letto: %s\n", save_path.c_str());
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
            std::printf("nessuna cavalcatura da addestrare\n");
            return 2;
        }
        monster_code = knight.mount;
        level = TrainingOpponentLevel(mount->base_level, knight.state.mount_level);
        std::printf("addestramento: %s di livello %d, %d secondi a turno\n", monster_code.c_str(), level,
                    TrainingTurnSeconds(knight.state.mount_level));
    }
    std::optional<Combatant> monster;
    std::string prize;
    bool lesson = false;
    if (!quest_code.empty()) {
        const auto quest = LoadQuestData("analysis/pak/Assets/Quests/" + quest_code + ".xml");
        if (!quest || quest_battle < 0 || quest_battle >= static_cast<int>(quest->battles.size()) || !hero) {
            std::printf("nessuna battaglia %d nella missione %s\n", quest_battle, quest_code.c_str());
            return 2;
        }
        const QuestBattle& battle = quest->battles[quest_battle];
        monster = QuestOpponent(setup, battle, hero->level, scale);
        monster_code = battle.monster;
        if (monster) {
            std::printf("Missione %s: %s (%s) di livello %d, vita %d\n", quest_code.c_str(),
                        texts.Get(battle.name_tag.empty() ? "[MONSTER_" + battle.monster + "_NAME]" : battle.name_tag).c_str(),
                        battle.monster.c_str(), monster->level, monster->life);
        }
        // Le lezioni iniziali: lo script della missione stesso indica le funzioni da richiamare.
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
            std::printf("Custode della runa %s: %s di livello %d\n", site.rune.c_str(), site.guard.c_str(), site.level);
        }
        if (prize.empty()) {
            std::printf("nessuna runa in %s. Rune custodite:\n", keeper_location.c_str());
            for (const RuneSite& site : sites) {
                std::printf("  %s  %s  %s livello %d\n", site.location.c_str(), site.rune.c_str(), site.guard.c_str(),
                            site.level);
            }
            return 2;
        }
    } else if (!siege_city.empty()) {
        monster = CityDefenders(setup, LoadWorldMap("analysis/pak/Assets"), siege_city);
        monster_code = "MCIT";
        if (!monster) {
            std::printf("nessuna città %s\n", siege_city.c_str());
            return 2;
        }
        std::printf("Assedio di %s: livello %d, vita %d\n", siege_city.c_str(), monster->level, monster->life);
    } else {
        monster = setup.Monster(monster_code, level, train);
    }
    if (!hero || !monster) {
        std::printf("combattente non preparato\n");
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
            std::printf("mossa (riga colonna s|d|a|g, m N [riga] [colonna], ? suggerimento, q esce): ");
            std::fflush(stdout);
            std::string line;
            if (!std::getline(std::cin, line) || line == "q") break;
            if (line == "?") {
                const Action hint = loop.Suggest();
                if (hint.slot >= 0) std::printf("suggerito: m %d\n", hint.slot + 1);
                else std::printf("suggerito: (%d,%d) con (%d,%d)\n", hint.y1, hint.x1, hint.y2, hint.x2);
                continue;
            }
            if (!Parse(line, *hero, spells, action)) {
                std::printf("comando non capito\n");
                continue;
            }
        }
        if (!loop.Play(action)) {
            std::printf("mossa non ammessa\n");
            if (automatic || loop.Current() == 1) break;
            continue;
        }
        ++moves;
    }
    if (!prize.empty() && loop.Over() && hero->life > 0) std::printf("runa ottenuta: %s\n", prize.c_str());
    for (const std::string& error : scripts.errors()) std::printf("errore di script: %s\n", error.c_str());
    const char* result = !loop.Over() ? "interrotta" : hero->life > 0 ? "vince l'eroe" : "vince il mostro";
    std::printf("%s dopo %d mosse (vita eroe %d, mostro %d)\n", result, moves, hero->life, monster->life);
    if (loop.Over()) {
        const Reward& reward = loop.reward();
        std::printf("raccolti in battaglia: %d oro, %d esperienza; premio: %d oro e %d esperienza, bonus astuzia %d e %d\n",
                    loop.battle_gold(), loop.battle_xp(), reward.gold, reward.xp, reward.bonus_gold, reward.bonus_xp);
        if (loaded) {  // il salvataggio non viene riscritto
            const auto profession = LoadProfessionData("analysis/pak/Assets/Professions/" + loaded->profession + ".xml");
            loaded->xp = std::min(loaded->xp + hero->xp - start_xp, 99999);
            if (profession && loaded->LevelUp(*profession)) {
                std::printf("passaggio di livello: ora %d, %d punti abilità da spendere\n", loaded->level, loaded->skill_points);
            } else if (profession) {
                std::printf("esperienza %d, al prossimo livello ne servono %d\n", loaded->xp,
                            XpForLevel(*profession, loaded->level + 1));
            }
        }
    }
    return scripts.errors().empty() && (loop.Over() || !automatic) ? 0 : 1;
}
