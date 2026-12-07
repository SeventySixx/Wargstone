#include "MonsterAI.hpp"

#include <algorithm>

namespace wargstone {

AiWeights InitAiWeights(const std::vector<std::vector<std::array<int, 4>>>& spell_costs, int difficulty, cDice& dice) {
    AiWeights weights{2, 2, 2, 2, 10, 1, 1, 20, 20, 20};  // 0x0015c300
    for (const auto& costs : spell_costs) {
        std::array<int, 4> sum{};
        int total = 0;
        for (const auto& cost : costs) {
            for (int k = 0; k < 4; ++k) {
                sum[k] += cost[k];
                total += cost[k];
            }
        }
        for (int k = 0; k < 4; ++k) {
            if (sum[k] <= 0) continue;
            const int share = total / sum[k];
            if (share < 3) {
                weights[k] = std::max(weights[k] + 2, 1);
            } else if (share <= 4) {
                weights[k] = std::max(weights[k] + 1, 1);
            }
        }
    }
    for (int& weight : weights) {
        const int jitter = dice.Roll(-2, 2);  // tirato per ogni voce, a qualunque difficoltà
        if (difficulty == 0) {
            weight = std::max(weight + jitter * 2, 1);
        } else if (difficulty == 1) {
            weight = std::max(weight + jitter, 1);
        }
    }
    return weights;
}

int ScoreLine(const LineMatch& line, int y, const AiWeights& weights, int difficulty, const AiOpponent& opponent,
              cDice& dice) {
    int score = y + line.length * 3;
    for (std::size_t k = 0; k < weights.size(); ++k) score += line.totals[k] * weights[k];
    if (line.length >= 4) score += 30;
    if (line.length >= 5) score += 30;

    if (difficulty == 0) {
        score += dice.Roll(-50, 50);
    } else if (difficulty == 1 && dice.Roll(1, 100) < 40) {
        score += dice.Roll(-20, 20);
    }

    const int value = opponent.controlled ? opponent.value : -1;
    if (difficulty < 2 && value >= 0) {
        const int total = opponent.controlled ? opponent.total : -1;
        int range = 0;
        if (value < 5) {
            range = 50 - value * 10;
        } else if (value < total / 4) {
            range = (total / 4 - value) * 20 + 30;
        } else if (value < total / 2) {
            range = (total / 2 - value) * 15 + 20;
        } else if (value < total * 3 / 4) {
            range = (total * 3 / 4 - value) * 10 + 10;
        }
        score += dice.Roll(-range, range);  // si tira anche con intervallo 0
    }
    return score;
}

BestMove EvaluateBoard(cGridManager grid, const AiWeights& weights, int difficulty, const AiOpponent& opponent,
                       cDice& dice, float wildcard_bonus) {
    struct Offset {
        int x, y;
    };
    // Inizi delle linee da controllare attorno allo scambio: tabelle a 0x002dd7a8, 0x002dd7b8, 0x002dd7e8, 0x002dd818.
    static constexpr Offset kSideRows[] = {{-2, 0}, {1, 0}};
    static constexpr Offset kSideColumns[] = {{0, -2}, {1, -2}, {0, -1}, {1, -1}, {0, 0}, {1, 0}};
    static constexpr Offset kDownRows[] = {{-2, 0}, {-1, 0}, {0, 0}, {-2, 1}, {-1, 1}, {0, 1}};
    static constexpr Offset kDownColumns[] = {{0, -2}, {0, 1}};

    BestMove best;
    for (int y = 1; y <= 8; ++y) {
        for (int x = 0; x < 8; ++x) {
            for (const bool horizontal : {true, false}) {
                if (horizontal ? x >= 7 : y >= 8) continue;
                const int x2 = horizontal ? x + 1 : x;
                const int y2 = horizontal ? y : y + 1;
                grid.Swap(x, y, x2, y2);
                bool any = false;
                int score = 0;
                const auto check = [&](const auto& offsets, bool line_horizontal) {
                    for (const Offset& offset : offsets) {
                        const int sx = x + offset.x, sy = y + offset.y;
                        const bool inside = line_horizontal ? sx >= 0 && sx < 6 && sy >= 1 && sy <= 8
                                                            : sx >= 0 && sx < 8 && sy >= 1 && sy <= 6;
                        if (!inside) continue;
                        const auto line = grid.MatchLine(sx, sy, line_horizontal, wildcard_bonus);
                        if (!line) continue;
                        any = true;
                        score += ScoreLine(*line, sy, weights, difficulty, opponent, dice);
                    }
                };
                if (horizontal) {
                    check(kSideRows, true);
                    check(kSideColumns, false);
                } else {
                    check(kDownRows, true);
                    check(kDownColumns, false);
                }
                grid.Swap(x, y, x2, y2);
                if (any && score > best.score) best = {true, x, y, horizontal, score};
            }
        }
    }
    return best;
}

}  // namespace wargstone
