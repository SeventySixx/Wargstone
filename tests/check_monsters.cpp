// Costruisce tutti i mostri dai file (analysis/pak, non versionati) e confronta con i mostri osservati nelle
// registrazioni (righe `E 1`, `I 1`, `K 1`): vita massima, mana massimi, oggetti e incantesimi.
// Uso: check_monsters [registrazione...]. Va eseguito dalla radice del progetto.
#include <cstdio>
#include <filesystem>
#include <fstream>
#include <map>
#include <set>
#include <sstream>
#include <string>

#include "GameData.hpp"

using namespace wargstone;
namespace fs = std::filesystem;

int main(int argc, char** argv) {
    std::map<std::string, MonsterData> monsters;
    int items = 0, effects = 0, bad = 0;
    for (const auto& entry : fs::directory_iterator("analysis/pak/Assets/Monsters")) {
        if (entry.path().extension() != ".xml") continue;
        if (const auto data = LoadMonsterData(entry.path().string())) monsters[data->code] = *data;
        else ++bad;
    }
    for (const auto& entry : fs::directory_iterator("analysis/pak/Assets/Items")) {
        if (entry.path().extension() == ".xml") LoadItemData(entry.path().string()) ? ++items : ++bad;
    }
    for (const auto& entry : fs::directory_iterator("analysis/pak/Assets/StatusEffects")) {
        if (entry.path().extension() == ".xml") LoadEffectData(entry.path().string()) ? ++effects : ++bad;
    }
    int professions = 0;
    for (const auto& entry : fs::directory_iterator("analysis/pak/Assets/Professions")) {
        if (entry.path().extension() != ".xml") continue;
        const auto data = LoadProfessionData(entry.path().string());
        data && data->life_per_level > 0 ? ++professions : ++bad;
    }
    std::printf("professioni %d\n", professions);
    std::printf("mostri %zu, oggetti %d, effetti %d, file non letti %d\n", monsters.size(), items, effects, bad);

    int checked = 0, different = 0;
    std::set<std::string> seen;
    for (int a = 1; a < argc; ++a) {
        std::ifstream in(argv[a]);
        std::string line, level_text;
        int max_life = 0;
        std::array<int, 4> max_mana{};
        std::vector<std::string> worn;
        while (std::getline(in, line)) {
            std::istringstream row(line);
            std::string tag;
            int who = -1;
            row >> tag >> who;
            if (who != 1) continue;
            if (tag == "E") {
                int skip, life;
                row >> skip >> life >> max_life;
                for (int k = 0; k < 4; ++k) row >> skip;
                for (int& m : max_mana) row >> m;
                bool plain = true;  // senza abilità temporanee, che cambiano i massimi
                for (int k = 0; k < 7; ++k) {
                    row >> skip;
                    plain = plain && skip == 0;
                }
                if (!plain) max_life = 0;
            } else if (tag == "I" && max_life > 0) {
                row >> level_text;
                worn.clear();
                for (std::string code; row >> code;) worn.push_back(code);
                const int level = std::stoi(level_text.substr(1));
                std::ostringstream key;
                key << level << ' ' << max_life;
                for (int m : max_mana) key << ' ' << m;
                for (const std::string& code : worn) key << ' ' << code;
                if (!seen.insert(key.str()).second) continue;
                // Mostri con gli stessi oggetti: almeno uno deve dare gli stessi massimi.
                std::string matches, candidates;
                for (const auto& [code, data] : monsters) {
                    if (data.items != worn) continue;
                    Combatant monster = MakeMonster(data, level);
                    StartBattleStats(monster, monster.max_life);
                    candidates += code + " ";
                    if (monster.max_life == max_life && monster.max_mana == max_mana) matches += code + " ";
                }
                if (candidates.empty()) continue;
                ++checked;
                if (matches.empty()) ++different;
                std::printf("%s: livello %d, vita %d, mana %d,%d,%d,%d -> con gli stessi oggetti %s, coincidono %s\n",
                            argv[a], level, max_life, max_mana[0], max_mana[1], max_mana[2], max_mana[3],
                            candidates.c_str(), matches.empty() ? "nessuno" : matches.c_str());
            }
        }
    }
    std::printf("mostri osservati confrontati %d (diversi %d)\n", checked, different);
    return bad || different ? 1 : 0;
}
