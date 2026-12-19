// The forge: creation of a runic item (battle of mode 5, without opponent).
#pragma once

#include <utility>
#include <vector>

#include "cDice.hpp"
#include "cGridManager.hpp"

namespace wargstone {

// [Read] 0x001476a0: difficulty = (sum of the diff_add of the three runes) x (product of the diff_mult). [Read]
// 0x0012c790: hammers to destroy = (difficulty - 100) / 55, between 1 and 21.
int ForgeTarget(int difficulty);
// [Read] 0x001476a0: index of the text FORGEITEMS_TARGET0..9 shown when choosing the runes.
int ForgeDifficultyLabel(int difficulty);

// [Read] 0x0016a640 (preparation), 0x001ac2d8 (long lines), 0x0012e830 (points). Three hammers on the initial board,
// others among the incoming gems; no wildcard, extra turn or penalty. Destroying hammers gives one point each and, if
// the target is not reached, empties the whole board. A line of 4 destroys the row or the column; one of 5 also all the
// gems of its type.
class ForgePuzzle {
public:
    ForgePuzzle(int target, unsigned seed);

    // Swaps two adjacent cells (x 0..7, y 1..8) and resolves. false, changing nothing, if it forms no line.
    bool Play(int x1, int y1, int x2, int y2);
    bool Forged() const { return score_ >= target_; }
    // Succeeded, or out of moves (failed).
    bool Over() const { return Forged() || !grid_.HasLegalMove(); }
    const cGridManager& grid() const { return grid_; }
    void Watch(BoardObserver watch) { watch_ = std::move(watch); }
    // The announcements of the step just reported to the watcher.
    const std::vector<BoardNote>& notes() const { return notes_; }
    int score() const { return score_; }
    int target() const { return target_; }

private:
    void Resolve();
    void ResolveLine(const Match& match, const std::vector<Match>& matches);
    void Destroy(int x, int y);
    void Explode(const std::vector<std::pair<int, int>>& red_skulls, const std::vector<Match>& matches);
    void Score(int hammers);

    int target_, score_ = 0;
    cDice dice_;
    cGridManager grid_;
    BoardObserver watch_;
    std::vector<BoardNote> notes_;
    void Step(BoardStep step) {
        if (watch_) watch_(step);
        notes_.clear();
    }
    IncomingGems queue_{};
};

}  // namespace wargstone
