#include "CapturePuzzle.hpp"

#include <cstdlib>

namespace wargstone {

namespace {

// Come nella battaglia: i teschi rossi abbinati o colpiti esplodono (senza premi: qui non servono).
void Explode(cGridManager& grid, const std::vector<std::pair<int, int>>& red_skulls, const std::vector<Match>& matches) {
    if (red_skulls.empty()) return;
    for (const cGridManager::Caught& caught : grid.Blast(red_skulls, matches)) {
        if (caught.gem == Gem::RedSkull) Explode(grid, {{caught.x, caught.y}}, matches);
    }
}

}  // namespace

CapturePuzzle::CapturePuzzle(const MonsterData& monster) {
    for (int row = 0; row < 8; ++row) grid_.SetTutorialRow(row, monster.capture[row]);
}

bool CapturePuzzle::Play(int x1, int y1, int x2, int y2) {
    const auto inside = [](int x, int y) { return x >= 0 && x < cGridManager::kWidth && y >= 1 && y < cGridManager::kRows; };
    if (!inside(x1, y1) || !inside(x2, y2) || std::abs(x1 - x2) + std::abs(y1 - y2) != 1) return false;
    if (!grid_.IsLegalMove(x1, y1, x2, y2)) return false;
    grid_.Swap(x1, y1, x2, y2);
    Step(BoardStep::Swapped);
    cDice unused(0);  // senza linee lunghe non si estrae nulla
    IncomingGems nothing{};
    for (auto matches = grid_.FindMatches(); !matches.empty(); matches = grid_.FindMatches()) {
        for (const Match& match : matches) {
            grid_.ClearLine(match, unused, false);
            Explode(grid_, match.line.red_skulls, matches);
        }
        Step(BoardStep::Cleared);
        grid_.Settle(nothing);
        Step(BoardStep::Fallen);
    }
    return true;
}

bool CapturePuzzle::Captured() const {
    for (int x = 0; x < cGridManager::kWidth; ++x) {
        for (int y = 1; y < cGridManager::kRows; ++y) {
            if (grid_.at(x, y) != Gem::Empty) return false;
        }
    }
    return true;
}

}  // namespace wargstone
