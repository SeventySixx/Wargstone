// Monster capture: a fixed board to be cleared completely (battle of mode 2).
#pragma once

#include <vector>

#include "GameData.hpp"
#include "cGridManager.hpp"

namespace wargstone {

// [Read] 0x00169040: the board is the one in the monster's file (rows 1-8), the queue of incoming gems is empty and
// flags +0x384..+0x38b are off: no new gems, wildcards, extra turns, long lines, monster moves or penalties for swaps
// that form no lines.
class CapturePuzzle {
public:
    explicit CapturePuzzle(const MonsterData& monster);

    // Swaps two adjacent cells (x 0..7, y 1..8) and resolves. false, changing nothing, if it forms no line.
    bool Play(int x1, int y1, int x2, int y2);
    // [Read] 0x001ab608: the trial ends when no moves are left; [Read] 0x001a9a38: it succeeds if the board is empty.
    bool Over() const { return !grid_.HasLegalMove(); }
    bool Captured() const;
    const cGridManager& grid() const { return grid_; }
    void Watch(BoardObserver watch) { watch_ = std::move(watch); }
    // The announcements of the step just reported to the watcher.
    const std::vector<BoardNote>& notes() const { return notes_; }

private:
    cGridManager grid_;
    BoardObserver watch_;
    std::vector<BoardNote> notes_;
    void Step(BoardStep step) {
        if (watch_) watch_(step);
        notes_.clear();
    }
};

}  // namespace wargstone
