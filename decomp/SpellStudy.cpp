#include "SpellStudy.hpp"

#include <algorithm>
#include <cstdlib>

namespace wargstone {

namespace {

constexpr int kScrolls = 4;        // obiettivo delle pergamene
constexpr int kScrollTotal = 8;    // voce delle pergamene in LineMatch::totals

}  // namespace

StudyTargets StudyTargetsFor(const Spell& spell) {
    const int most = *std::max_element(spell.cost.begin(), spell.cost.end());
    const int base = spell.score / 7 + most * 4 + spell.cost[0] + spell.cost[1] + spell.cost[2] + spell.cost[3];
    std::array<int, 4> order{0, 1, 2, 3};
    std::stable_sort(order.begin(), order.end(), [&](int a, int b) { return spell.cost[a] > spell.cost[b]; });
    StudyTargets targets{};
    targets[order[0]] = base;
    targets[order[1]] = base * 3 / 4;
    targets[order[2]] = base / 2;
    targets[order[3]] = base / 4;
    targets[kScrolls] = (spell.score - 100) / 50;
    for (int& target : targets) target = std::max(target, 3);
    return targets;
}

SpellStudy::SpellStudy(Combatant& hero, const StudyTargets& targets, unsigned seed)
    : hero_(hero), targets_(targets), grid_dice_(seed), chance_dice_(seed + 1) {
    const std::array<Gem, 64> initial = MakeInitialGems(grid_dice_);
    IncomingGems incoming{};
    std::copy(initial.begin(), initial.end(), incoming.begin());
    grid_.Settle(incoming);
    queue_ = MakeIncomingGems(grid_dice_);
}

bool SpellStudy::Play(int x1, int y1, int x2, int y2) {
    const auto inside = [](int x, int y) { return x >= 0 && x < cGridManager::kWidth && y >= 1 && y < cGridManager::kRows; };
    if (Over() || !inside(x1, y1) || !inside(x2, y2) || std::abs(x1 - x2) + std::abs(y1 - y2) != 1) return false;
    if (!grid_.IsLegalMove(x1, y1, x2, y2)) return false;
    grid_.Swap(x1, y1, x2, y2);
    Step(BoardStep::Swapped);
    Resolve();
    return true;
}

void SpellStudy::Resolve() {
    int cascades = 0;
    while (!Learned()) {
        const auto matches = grid_.FindMatches(BonusCurve(Skill(hero_, 5)));
        if (matches.empty()) break;
        // Prima si svuotano tutte le linee, poi se ne applicano gli effetti.
        for (const Match& match : matches) grid_.ClearLine(match, grid_dice_, false);
        for (const Match& match : matches) {
            const int length = match.line.length, middle = (length - 1) / 2;
            if (length >= 4) {
                notes_.push_back({BoardNote::Kind::LongLine, match.x + (match.horizontal ? middle : 0),
                                  match.y + (match.horizontal ? 0 : middle), length});
            }
            ResolveLine(match, matches);
            if (Learned()) {
                Step(BoardStep::Cleared);
                return;
            }
        }
        // [Letta] 0x001ab6d8 e 0x00153708: alla quinta cascata di fila spariscono teschi, stelle e oro.
        if (++cascades == 5) {
            notes_.push_back({BoardNote::Kind::HeroicEffort});
            ClearUseless();
        }
        Step(BoardStep::Cleared);
        grid_.Settle(queue_);
        Step(BoardStep::Fallen);
        queue_ = MakeIncomingGems(grid_dice_);
    }
}

void SpellStudy::ResolveLine(const Match& match, const std::vector<Match>& matches) {
    const int length = match.line.length;
    const auto scroll = [&](int i) {
        grid_.set(match.x + (match.horizontal ? i : 0), match.y + (match.horizontal ? 0 : i), Gem::Scroll);
    };
    if (length == 4) scroll(2);
    if (length >= 5) {
        scroll(1);
        scroll(3);
    }
    const float long_factor = length >= 5 ? 3.0f : length == 4 ? 2.0f : 1.0f;
    // Stesso ordine delle voci dei premi in battaglia: mana, oro, stelle, teschi, poi teschi rossi e pergamene.
    for (const int kind : {0, 1, 2, 3, 5, 6, 4, 7, kScrollTotal}) {
        const int value = match.line.totals[kind];
        if (value < 1) continue;
        if (kind < 4 || kind == kScrollTotal) {
            float factor = long_factor;
            if (kind < 4) factor *= (BonusCurve(Skill(hero_, kind)) + 100.0f) / 100.0f;
            const int amount = factor != 1.0f ? static_cast<int>(factor * static_cast<float>(value) + 0.99f) : value;
            Count(kind < 4 ? kind : kScrolls, amount);
        }
        // Jolly casuale dall'abilità, come in battaglia (i turni extra qui non ci sono).
        if (kind < 7 && length < 5 &&
            chance_dice_.Roll(1, 100) < static_cast<int>(ChanceCurve(Skill(hero_, kind)) * 0.125f)) {
            grid_.PlaceChanceWildcard(match, grid_dice_);
        }
    }
    Explode(match.line.red_skulls, matches);
}

void SpellStudy::ClearUseless() {
    for (int x = 0; x < cGridManager::kWidth; ++x) {
        for (int y = 1; y < cGridManager::kRows; ++y) {
            const Gem gem = grid_.at(x, y);
            if (gem != Gem::Skull && gem != Gem::Star && gem != Gem::Gold && gem != Gem::RedSkull) continue;
            grid_.set(x, y, Gem::Empty);
            if (gem == Gem::RedSkull) Explode({{x, y}}, {});
        }
    }
}

// [Letta] 0x001acd38 (voce 7): le gemme colpite contano una a una, senza moltiplicatori.
void SpellStudy::Explode(const std::vector<std::pair<int, int>>& red_skulls, const std::vector<Match>& matches) {
    if (red_skulls.empty()) return;
    for (const cGridManager::Caught& caught : grid_.Blast(red_skulls, matches)) {
        if (IsMana(caught.gem)) Count(static_cast<int>(caught.gem) - 1, 1);
        if (caught.gem == Gem::Scroll) Count(kScrolls, 1);
        if (caught.gem == Gem::RedSkull) Explode({{caught.x, caught.y}}, matches);
    }
}

void SpellStudy::Count(int target, int amount) {
    const bool was_done = progress_[target] >= targets_[target];
    progress_[target] = std::min(progress_[target] + amount, targets_[target]);
    if (was_done || progress_[target] < targets_[target] || Learned()) return;
    notes_.push_back({BoardNote::Kind::Category});
    const Gem done = target == kScrolls ? Gem::Scroll : static_cast<Gem>(target + 1);
    for (int x = 0; x < cGridManager::kWidth; ++x) {
        for (int y = 1; y < cGridManager::kRows; ++y) {
            if (grid_.at(x, y) == done) grid_.set(x, y, Gem::Empty);
        }
    }
}

}  // namespace wargstone
