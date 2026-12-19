#include "ForgePuzzle.hpp"

#include <algorithm>
#include <cstdlib>

namespace wargstone {

namespace {

constexpr Gem kHammer = Gem::Hammer;
constexpr int kHammerTotal = 9;  // hammer entry in LineMatch::totals

}  // namespace

int ForgeTarget(int difficulty) { return std::clamp((difficulty - 100) / 55, 1, 21); }

int ForgeDifficultyLabel(int difficulty) { return std::clamp(ForgeTarget(difficulty) * 10 / 21 - 1, 0, 9); }

ForgePuzzle::ForgePuzzle(int target, unsigned seed) : target_(target), dice_(seed) {
    const std::array<Gem, 64> initial = MakeInitialGems(dice_);
    IncomingGems incoming{};
    std::copy(initial.begin(), initial.end(), incoming.begin());
    // One hammer in columns 0..2, one in 5..7 and one in 3..4.
    for (const auto& [low, high] : {std::pair{0, 2}, std::pair{5, 7}, std::pair{3, 4}}) {
        const int x = dice_.Roll(low, high);
        incoming[x * 8 + dice_.Roll(0, 7)] = kHammer;
    }
    grid_.Settle(incoming);
    queue_ = MakeIncomingGems(dice_, true);
}

bool ForgePuzzle::Play(int x1, int y1, int x2, int y2) {
    const auto inside = [](int x, int y) { return x >= 0 && x < cGridManager::kWidth && y >= 1 && y < cGridManager::kRows; };
    if (Over() || !inside(x1, y1) || !inside(x2, y2) || std::abs(x1 - x2) + std::abs(y1 - y2) != 1) return false;
    if (!grid_.IsLegalMove(x1, y1, x2, y2)) return false;
    grid_.Swap(x1, y1, x2, y2);
    Step(BoardStep::Swapped);
    Resolve();
    return true;
}

void ForgePuzzle::Resolve() {
    int cascades = 0;
    while (!Forged()) {
        const auto matches = grid_.FindMatches(0.0f);
        if (matches.empty()) break;
        // First all the lines are cleared, then their effects are applied.
        for (const Match& match : matches) grid_.ClearLine(match, dice_, false);
        for (const Match& match : matches) {
            const int length = match.line.length, middle = (length - 1) / 2;
            if (length >= 4) {
                notes_.push_back({BoardNote::Kind::LongLine, match.x + (match.horizontal ? middle : 0),
                                  match.y + (match.horizontal ? 0 : middle), length});
            }
            ResolveLine(match, matches);
        }
        // [Read] 0x001ab6d8 and 0x0012d1a8: at the fifth cascade in a row a hammer appears.
        if (++cascades == 5 && !Forged()) {
            int x = 0, y = 0;
            do {
                x = dice_.Roll(0, 7);
                y = dice_.Roll(1, 8);
            } while (grid_.at(x, y) == kHammer);
            grid_.set(x, y, kHammer);
            notes_.push_back({BoardNote::Kind::HeroicEffort});
        }
        Step(BoardStep::Cleared);
        grid_.Settle(queue_);
        Step(BoardStep::Fallen);
        queue_ = MakeIncomingGems(dice_, true);
    }
}

void ForgePuzzle::ResolveLine(const Match& match, const std::vector<Match>& matches) {
    const int length = match.line.length;
    if (length >= 4) {
        // [Read] 0x0012d2d8: the points beyond the first are added first, because the first destroyed hammer empties
        // the board.
        const auto cell = [&](int i) {
            return match.horizontal ? std::pair{i, match.y} : std::pair{match.x, i + 1};
        };
        int hammers = 0;
        for (int i = 0; i < 8; ++i) hammers += grid_.at(cell(i).first, cell(i).second) == kHammer;
        if (hammers > 1) score_ = std::min(score_ + hammers - 1, target_);
        for (int i = 0; i < 8; ++i) Destroy(cell(i).first, cell(i).second);
    }
    if (length >= 5) {
        // [Read] 0x001ac2d8 and 0x0012d440: the type is the first entry of the line that is worth at least 5.
        constexpr std::pair<int, Gem> kKinds[] = {{0, Gem::Earth}, {1, Gem::Fire}, {2, Gem::Air},  {3, Gem::Water},
                                                  {4, Gem::Skull}, {5, Gem::Gold}, {6, Gem::Star}, {9, kHammer}};
        for (const auto& [total, gem] : kKinds) {
            if (match.line.totals[total] < 5) continue;
            for (int x = 0; x < cGridManager::kWidth; ++x) {
                for (int y = 1; y < cGridManager::kRows; ++y) {
                    if (grid_.at(x, y) == gem || (gem == Gem::Skull && grid_.at(x, y) == Gem::RedSkull)) Destroy(x, y);
                }
            }
            break;
        }
    }
    Explode(match.line.red_skulls, matches);
    Score(match.line.totals[kHammerTotal]);
}

// [Read] 0x001a95a8: the gem hit counts as a line of one.
void ForgePuzzle::Destroy(int x, int y) {
    const Gem gem = grid_.at(x, y);
    grid_.set(x, y, Gem::Empty);
    if (gem == kHammer) Score(1);
    if (gem == Gem::RedSkull) Explode({{x, y}}, {});
}

void ForgePuzzle::Explode(const std::vector<std::pair<int, int>>& red_skulls, const std::vector<Match>& matches) {
    if (red_skulls.empty()) return;
    for (const cGridManager::Caught& caught : grid_.Blast(red_skulls, matches)) {
        if (caught.gem == kHammer) Score(1);
        if (caught.gem == Gem::RedSkull) Explode({{caught.x, caught.y}}, matches);
    }
}

void ForgePuzzle::Score(int hammers) {
    if (hammers < 1) return;
    score_ = std::min(score_ + hammers, target_);
    if (Forged()) return;
    notes_.push_back({BoardNote::Kind::Hammer});
    for (int x = 0; x < cGridManager::kWidth; ++x) {
        for (int y = 1; y < cGridManager::kRows; ++y) grid_.set(x, y, Gem::Empty);
    }
}

}  // namespace wargstone
