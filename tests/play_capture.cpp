// La cattura di un mostro, a mano (righe e colonne 1..8, direzioni s d a g come in play_battle) o risolta:
//   play_capture MWLF          gioca
//   play_capture MWLF --solve  stampa una soluzione
//   play_capture --all         cerca una soluzione per ogni mostro
#include <array>
#include <cstdio>
#include <filesystem>
#include <iostream>
#include <sstream>
#include <string>
#include <unordered_set>
#include <vector>

#include "CapturePuzzle.hpp"

using namespace wargstone;

namespace {

const std::string kMonsters = "analysis/pak/Assets/Monsters/";

struct Move {
    int x, y, to_x, to_y;
};

std::string Key(const cGridManager& grid) {
    std::string key;
    for (int y = 1; y < cGridManager::kRows; ++y) {
        for (int x = 0; x < cGridManager::kWidth; ++x) key += static_cast<char>('A' + static_cast<int>(grid.at(x, y)));
    }
    return key;
}

// Una o due gemme di un tipo non si possono più abbinare, a meno che un teschio rosso le spazzi via.
bool Dead(const cGridManager& grid) {
    std::array<int, 16> count{};
    for (int y = 1; y < cGridManager::kRows; ++y) {
        for (int x = 0; x < 8; ++x) ++count[static_cast<int>(grid.at(x, y))];
    }
    if (count[static_cast<int>(Gem::RedSkull)] > 0) return false;
    for (int gem = 1; gem <= static_cast<int>(Gem::Gold); ++gem) {
        if (count[gem] == 1 || count[gem] == 2) return true;
    }
    return false;
}

// Ricerca in profondità; non fa parte del gioco, serve a controllare che le regole rendano risolvibili le griglie.
bool Solve(const CapturePuzzle& puzzle, std::vector<Move>& moves, std::unordered_set<std::string>& seen) {
    if (puzzle.Captured()) return true;
    if (Dead(puzzle.grid()) || seen.size() > 20000000 || !seen.insert(Key(puzzle.grid())).second) return false;
    for (int y = 8; y >= 1; --y) {
        for (int x = 0; x < 8; ++x) {
            for (const Move move : {Move{x, y, x + 1, y}, Move{x, y, x, y - 1}}) {
                CapturePuzzle next = puzzle;
                if (!next.Play(move.x, move.y, move.to_x, move.to_y)) continue;
                moves.push_back(move);
                if (Solve(next, moves, seen)) return true;
                moves.pop_back();
            }
        }
    }
    return false;
}

void Show(const cGridManager& grid) {
    std::printf("     1 2 3 4 5 6 7 8\n");
    for (int y = 1; y < cGridManager::kRows; ++y) {
        std::printf("  %d  ", y);
        for (int x = 0; x < 8; ++x) std::printf("%c ", "-GRYBS*O-------X"[static_cast<int>(grid.at(x, y))]);
        std::printf("\n");
    }
}

char Direction(const Move& move) {
    if (move.to_x > move.x) return 'd';
    if (move.to_x < move.x) return 's';
    return move.to_y > move.y ? 'a' : 'g';
}

}  // namespace

int main(int argc, char** argv) {
    const std::string first = argc > 1 ? argv[1] : "MWLF";
    if (first == "--all") {
        int total = 0, solved = 0;
        for (const auto& entry : std::filesystem::directory_iterator(kMonsters)) {
            std::fflush(stdout);
            if (entry.path().extension() != ".xml") continue;
            const auto data = LoadMonsterData(entry.path().string());
            if (!data) continue;
            std::vector<Move> moves;
            std::unordered_set<std::string> seen;
            ++total;
            if (Solve(CapturePuzzle(*data), moves, seen)) {
                ++solved;
            } else {
                std::printf("%s: nessuna soluzione (%zu posizioni)%s\n", data->code.c_str(), seen.size(),
                            data->boss ? " [boss]" : "");
            }
        }
        std::printf("risolte %d griglie su %d\n", solved, total);
        return solved == total ? 0 : 1;
    }
    const auto data = LoadMonsterData(kMonsters + first + ".xml");
    if (!data) {
        std::printf("mostro non trovato: eseguire dalla radice del progetto\n");
        return 2;
    }
    CapturePuzzle puzzle(*data);
    if (argc > 2 && std::string(argv[2]) == "--solve") {
        std::vector<Move> moves;
        std::unordered_set<std::string> seen;
        Show(puzzle.grid());
        if (!Solve(puzzle, moves, seen)) {
            std::printf("nessuna soluzione\n");
            return 1;
        }
        std::printf("mosse (riga colonna direzione):\n");
        for (const Move& move : moves) std::printf("  %d %d %c\n", move.y, move.x + 1, Direction(move));
        return 0;
    }
    while (!puzzle.Over()) {
        Show(puzzle.grid());
        std::printf("mossa (riga colonna s|d|a|g, q esce): ");
        std::fflush(stdout);
        std::string line;
        if (!std::getline(std::cin, line) || line == "q") return 0;
        std::istringstream in(line);
        int row = 0, column = 0;
        char direction = 0;
        in >> row >> column >> direction;
        const int x = column - 1;
        const int to_x = x + (direction == 'd') - (direction == 's');
        const int to_y = row + (direction == 'a') - (direction == 'g');
        if (!puzzle.Play(x, row, to_x, to_y)) std::printf("mossa non ammessa\n");
    }
    Show(puzzle.grid());
    std::printf("%s\n", puzzle.Captured() ? "catturato" : "cattura fallita");
    return 0;
}
