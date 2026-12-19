// The study of a spell from a prisoner (Mage's Tower): battle of mode 6, without opponent.
#pragma once

#include <array>
#include <vector>

#include "BoardRewards.hpp"
#include "Spells.hpp"
#include "cDice.hpp"
#include "cGridManager.hpp"

namespace wargstone {

// Targets in the order earth, fire, air, water, scrolls.
using StudyTargets = std::array<int, 5>;

// [Read] 0x00152a00: scrolls = (score - 100) / 50; base = score / 7 + 4 x maximum cost + sum of the costs, given to the
// element that costs most, then 3/4, 1/2 and 1/4 to the others in order of cost. Every target is at least 3.
StudyTargets StudyTargetsFor(const Spell& spell);

// [Read] 0x0016a060 (preparation), 0x001ac2d8 / 0x001acd38 (lines) and 0x00154a98 (count): normal gems come in, there
// are no extra turns or penalties; a line of 4 leaves a scroll and counts double, one of 5 leaves two and counts
// triple; a reached target removes the gems of that type from the board.
class SpellStudy {
public:
    SpellStudy(Combatant& hero, const StudyTargets& targets, unsigned seed);

    // Swaps two adjacent cells (x 0..7, y 1..8) and resolves. false, changing nothing, if it forms no line.
    bool Play(int x1, int y1, int x2, int y2);
    bool Learned() const { return progress_ == targets_; }
    // Succeeded, or out of moves (failed).
    bool Over() const { return Learned() || !grid_.HasLegalMove(); }
    const cGridManager& grid() const { return grid_; }
    void Watch(BoardObserver watch) { watch_ = std::move(watch); }
    // The announcements of the step just reported to the watcher.
    const std::vector<BoardNote>& notes() const { return notes_; }
    const StudyTargets& targets() const { return targets_; }
    const StudyTargets& progress() const { return progress_; }

private:
    void ResolveLine(const Match& match, const std::vector<Match>& matches);
    void Explode(const std::vector<std::pair<int, int>>& red_skulls, const std::vector<Match>& matches);
    void Count(int target, int amount);
    void ClearUseless();
    void Resolve();

    Combatant& hero_;
    StudyTargets targets_{}, progress_{};
    cDice grid_dice_, chance_dice_;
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
