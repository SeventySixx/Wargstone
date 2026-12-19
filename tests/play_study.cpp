// The study of a spell with the hero of the save (rows and columns 1..8, directions s d a g):
//   play_study CODE [--seed N] [--auto]
// With --auto it chooses every time the swap that advances the targets the most.
#include <cstdio>
#include <iostream>
#include <sstream>
#include <string>

#include "BattleSetup.hpp"
#include "HeroSave.hpp"
#include "ScriptHost.hpp"
#include "SpellStudy.hpp"

using namespace wargstone;

namespace {

void Show(const SpellStudy& study) {
    std::printf("     1 2 3 4 5 6 7 8\n");
    for (int y = 1; y < cGridManager::kRows; ++y) {
        std::printf("  %d  ", y);
        for (int x = 0; x < 8; ++x) {
            std::printf("%c ", "-GRYBS*O2345678XP-"[static_cast<int>(study.grid().at(x, y))]);
        }
        std::printf("\n");
    }
    const char* const names[5] = {"terra", "fuoco", "aria", "acqua", "pergamene"};
    for (int k = 0; k < 5; ++k) std::printf("  %s %d/%d", names[k], study.progress()[k], study.targets()[k]);
    std::printf("\n");
}

int Total(const StudyTargets& values) { return values[0] + values[1] + values[2] + values[3] + values[4]; }

}  // namespace

int main(int argc, char** argv) {
    std::string code = "SWTD";
    unsigned seed = 1;
    bool automatic = false;
    for (int a = 1; a < argc; ++a) {
        const std::string option = argv[a];
        if (option == "--auto") automatic = true;
        else if (option == "--seed" && a + 1 < argc) seed = static_cast<unsigned>(std::stoul(argv[++a]));
        else code = option;
    }
    cDice script_dice(seed + 4);
    ScriptHost scripts(script_dice);
    SpellTable spells;
    BattleSetup setup(scripts, spells);
    const auto records = ReadSaveRecords("analysis/save/pq/BESLES-54995/BESLES-54995");
    const auto saved = records && !records->empty() ? ParseHero(records->front()) : std::nullopt;
    if (!setup.Load() || !saved || !spells.LoadXmlFile("analysis/pak/Assets/Spells/" + code + ".xml")) {
        std::printf("dati, salvataggio o incantesimo non trovati: eseguire dalla radice del progetto\n");
        return 2;
    }
    auto hero = setup.Hero(saved->Setup());
    if (!hero) return 2;
    SpellStudy study(*hero, StudyTargetsFor(*spells.Find(code)), seed);
    while (!study.Over()) {
        if (automatic) {
            int best = -1, bx = 0, by = 0, tx = 0, ty = 0;
            for (int y = 1; y < 9; ++y) {
                for (int x = 0; x < 8; ++x) {
                    for (const bool across : {true, false}) {
                        const int to_x = x + across, to_y = y + !across;
                        if (to_x > 7 || to_y > 8 || !study.grid().IsLegalMove(x, y, to_x, to_y)) continue;
                        // Tries on a copy, dice included: it already knows how it will go (it only serves to test the
                        // rules).
                        SpellStudy trial = study;
                        trial.Play(x, y, to_x, to_y);
                        const int score = Total(trial.progress()) + 10 * (trial.progress()[4] - study.progress()[4]) +
                                          (trial.Over() && !trial.Learned() ? -1000 : 0) + 1000;
                        if (score > best) best = score, bx = x, by = y, tx = to_x, ty = to_y;
                    }
                }
            }
            study.Play(bx, by, tx, ty);
            continue;
        }
        Show(study);
        std::printf("mossa (riga colonna s|d|a|g, q esce): ");
        std::fflush(stdout);
        std::string line;
        if (!std::getline(std::cin, line) || line == "q") return 0;
        std::istringstream in(line);
        int row = 0, column = 0;
        char direction = 0;
        in >> row >> column >> direction;
        const int x = column - 1;
        if (!study.Play(x, row, x + (direction == 'd') - (direction == 's'), row + (direction == 'a') - (direction == 'g'))) {
            std::printf("mossa non ammessa\n");
        }
    }
    Show(study);
    std::printf("%s\n", study.Learned() ? "incantesimo appreso" : "studio fallito");
    return 0;
}
