// The capture of a monster, by hand (rows and columns 1..8, directions s d a g as in play_battle) or solved:
//   play_capture MWLF          play
//   play_capture MWLF --solve  prints a solution
//   play_capture --all         looks for a solution for every monster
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

// One or two gems of a type can no longer be matched, unless a red skull sweeps them away.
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

// Depth-first search; not part of the game, it serves to check that the rules make the grids solvable.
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
    if (move.to_x > move.x) return 'r';
    if (move.to_x < move.x) return 'l';
    return move.to_y > move.y ? 'u' : 'd';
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
                std::printf("%s: no solution (%zu positions)%s\n", data->code.c_str(), seen.size(),
                            data->boss ? " [boss]" : "");
            }
        }
        std::printf("solved %d grids of %d\n", solved, total);
        return solved == total ? 0 : 1;
    }
    const auto data = LoadMonsterData(kMonsters + first + ".xml");
    if (!data) {
        std::printf("monster not found: run from the project root\n");
        return 2;
    }
    CapturePuzzle puzzle(*data);
    if (argc > 2 && std::string(argv[2]) == "--solve") {
        std::vector<Move> moves;
        std::unordered_set<std::string> seen;
        Show(puzzle.grid());
        if (!Solve(puzzle, moves, seen)) {
            std::printf("no solution\n");
            return 1;
        }
        std::printf("moves (row column direction):\n");
        for (const Move& move : moves) std::printf("  %d %d %c\n", move.y, move.x + 1, Direction(move));
        return 0;
    }
    while (!puzzle.Over()) {
        Show(puzzle.grid());
        std::printf("move (row column l|r|u|d, q quits): ");
        std::fflush(stdout);
        std::string line;
        if (!std::getline(std::cin, line) || line == "q") return 0;
        std::istringstream in(line);
        int row = 0, column = 0;
        char direction = 0;
        in >> row >> column >> direction;
        const int x = column - 1;
        const int to_x = x + (direction == 'r') - (direction == 'l');
        const int to_y = row + (direction == 'u') - (direction == 'd');
        if (!puzzle.Play(x, row, to_x, to_y)) std::printf("move not allowed\n");
    }
    Show(puzzle.grid());
    std::printf("%s\n", puzzle.Captured() ? "captured" : "capture failed");
    return 0;
}
