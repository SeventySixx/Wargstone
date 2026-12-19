// The forge (rows and columns 1..8, directions s d a g; H = hammer):
//   play_forge BASE MODIFIER POWER [--seed N] [--auto]   (for example UDAG UCRA UFIR)
//   play_forge --list                                      combinations of the runes of the saved hero With --auto it
//   chooses every time the swap that gives most points.
#include <cstdio>
#include <iostream>
#include <sstream>
#include <string>
#include <vector>

#include "ForgePuzzle.hpp"
#include "HeroSave.hpp"
#include "RuneTable.hpp"

using namespace wargstone;

namespace {

void Show(const ForgePuzzle& forge) {
    std::printf("     1 2 3 4 5 6 7 8\n");
    for (int y = 1; y < cGridManager::kRows; ++y) {
        std::printf("  %d  ", y);
        for (int x = 0; x < 8; ++x) {
            std::printf("%c ", "-GRYBS*O2345678XPH"[static_cast<int>(forge.grid().at(x, y))]);
        }
        std::printf("\n");
    }
    std::printf("  punti %d/%d\n", forge.score(), forge.target());
}

}  // namespace

int main(int argc, char** argv) {
    RuneTable runes;
    if (!runes.Load("analysis/pak/Assets/Runes/Runes.xml")) {
        std::printf("rune non trovate: eseguire dalla radice del progetto\n");
        return 2;
    }
    std::vector<std::string> ids;
    unsigned seed = 1;
    bool automatic = false;
    for (int a = 1; a < argc; ++a) {
        const std::string option = argv[a];
        if (option == "--list") {
            const auto records = ReadSaveRecords("analysis/save/pq/BESLES-54995/BESLES-54995");
            const auto hero = records && !records->empty() ? ParseHero(records->front()) : std::nullopt;
            if (!hero) return 2;
            for (const std::string& base : hero->runes) {
                for (const std::string& modifier : hero->runes) {
                    for (const std::string& power : hero->runes) {
                        const auto craft = runes.Craft(base, modifier, power);
                        if (!craft) continue;
                        std::printf("%s %s %s  difficoltà %d (testo %d), punti %d\n", base.c_str(), modifier.c_str(),
                                    power.c_str(), craft->difficulty, ForgeDifficultyLabel(craft->difficulty),
                                    ForgeTarget(craft->difficulty));
                    }
                }
            }
            return 0;
        }
        if (option == "--auto") automatic = true;
        else if (option == "--seed" && a + 1 < argc) seed = static_cast<unsigned>(std::stoul(argv[++a]));
        else ids.push_back(option);
    }
    if (ids.empty()) ids = {"UDAG", "UCRA", "UFIR"};
    const auto craft = ids.size() == 3 ? runes.Craft(ids[0], ids[1], ids[2]) : std::nullopt;
    if (!craft) {
        std::printf("servono una runa di base, una di modifica e una di potenza\n");
        return 2;
    }
    ForgePuzzle forge(ForgeTarget(craft->difficulty), seed);
    while (!forge.Over()) {
        if (automatic) {
            int best = -1, bx = 0, by = 0, tx = 0, ty = 0;
            for (int y = 1; y < 9; ++y) {
                for (int x = 0; x < 8; ++x) {
                    for (const bool across : {true, false}) {
                        const int to_x = x + across, to_y = y + !across;
                        if (to_x > 7 || to_y > 8 || !forge.grid().IsLegalMove(x, y, to_x, to_y)) continue;
                        // Tries on a copy, dice included: it already knows how it will go (it only serves to test the
                        // rules).
                        ForgePuzzle trial = forge;
                        trial.Play(x, y, to_x, to_y);
                        const int score = 10 * trial.score() + (trial.Over() && !trial.Forged() ? 0 : 5);
                        if (score > best) best = score, bx = x, by = y, tx = to_x, ty = to_y;
                    }
                }
            }
            forge.Play(bx, by, tx, ty);
            continue;
        }
        Show(forge);
        std::printf("mossa (riga colonna s|d|a|g, q esce): ");
        std::fflush(stdout);
        std::string line;
        if (!std::getline(std::cin, line) || line == "q") return 0;
        std::istringstream in(line);
        int row = 0, column = 0;
        char direction = 0;
        in >> row >> column >> direction;
        const int x = column - 1;
        if (!forge.Play(x, row, x + (direction == 'd') - (direction == 's'), row + (direction == 'a') - (direction == 'g'))) {
            std::printf("mossa non ammessa\n");
        }
    }
    Show(forge);
    std::printf("%s %s\n", forge.Forged() ? "oggetto creato:" : "forgiatura fallita:", craft->item.c_str());
    return 0;
}
