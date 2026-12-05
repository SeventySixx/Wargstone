// Ricalcola con il codice ricostruito gli eventi catturati da tools/pcsx2_trace_board.py.
// Uso: replay_board FILE (i file catturati restano in analysis/, fuori dal repository).
#include <cstdio>
#include <fstream>
#include <sstream>
#include <string>

#include "cGridManager.hpp"

using namespace wargstone;

int main(int argc, char** argv) {
    if (argc != 2) return 2;
    std::ifstream in(argv[1]);
    int matches = 0, bad_matches = 0, bonus = 0, rolls = 0, bad_rolls = 0, gems = 0;
    std::string line;
    // Passi di risoluzione: dal precedente si prevede la griglia del successivo.
    cGridManager expected;
    bool have_expected = false;
    int steps = 0, predicted = 0, different = 0;
    cDice unused(0);
    while (std::getline(in, line)) {
        std::istringstream fields(line);
        char kind = 0;
        fields >> kind;
        if (kind == 'M') {
            int x, y, horizontal, length, multiplier, totals[10];
            fields >> x >> y >> horizontal >> length >> multiplier;
            for (int& total : totals) fields >> total;
            cGridManager grid;
            for (int cx = 0; cx < cGridManager::kWidth; ++cx) {
                for (int cy = 0; cy < cGridManager::kRows; ++cy) {
                    int value;
                    fields >> value;
                    grid.set(cx, cy, static_cast<Gem>(value));
                }
            }
            ++matches;
            const auto match = grid.MatchLine(x, y, horizontal != 0);
            bool same = match && match->length == length;
            if (same && match->multiplier != multiplier) ++bonus;  // bonus ai jolly non noto
            // I totali del gioco sono catturati prima della moltiplicazione.
            for (int k = 0; same && k < 10; ++k) same = match->totals[k] == totals[k] * match->multiplier;
            if (!same) {
                ++bad_matches;
                std::printf("linea diversa: x=%d y=%d orizzontale=%d lunghezza=%d\n", x, y, horizontal, length);
            }
        } else if (kind == 'R') {
            unsigned raw;
            int result;
            fields >> raw >> result;
            ++rolls;
            if (cDice::Face(raw, 99) != result && cDice::Face(raw, 101) != result &&
                cDice::Face(raw, 102) != result) {
                ++bad_rolls;
                std::printf("estrazione diversa: valore=%u risultato=%d\n", raw, result);
            }
        } else if (kind == 'S') {
            cGridManager grid;
            for (int x = 0; x < cGridManager::kWidth; ++x) {
                for (int y = 0; y < cGridManager::kRows; ++y) {
                    int value;
                    fields >> value;
                    grid.set(x, y, static_cast<Gem>(value));
                }
            }
            IncomingGems queue{};
            for (Gem& gem : queue) {
                int value;
                fields >> value;
                gem = static_cast<Gem>(value);
            }
            ++steps;
            if (have_expected) {
                ++predicted;
                int wrong = 0;
                for (int x = 0; x < cGridManager::kWidth; ++x) {
                    for (int y = 0; y < cGridManager::kRows; ++y) {
                        const Gem a = expected.at(x, y), b = grid.at(x, y);
                        // Il valore del jolly creato da una linea di 5 non è prevedibile qui.
                        if (a != b && !(IsWildcard(a) && IsWildcard(b))) ++wrong;
                    }
                }
                if (wrong) {
                    ++different;
                    std::printf("passo %d: %d celle diverse dal previsto\n", steps, wrong);
                }
            }
            const auto matches = grid.FindMatches();
            have_expected = !matches.empty();
            if (have_expected) {
                grid.RemoveMatches(matches, unused);
                grid.Settle(queue);
                expected = grid;
            }
        } else if (kind == 'G') {
            ++gems;
        }
    }
    std::printf("linee %d (diverse %d, moltiplicatore diverso %d); estrazioni %d (diverse %d); gemme %d\n",
                matches, bad_matches, bonus, rolls, bad_rolls, gems);
    std::printf("passi %d; griglie previste %d (diverse %d)\n", steps, predicted, different);
    return bad_matches || bad_rolls || different ? 1 : 0;
}
