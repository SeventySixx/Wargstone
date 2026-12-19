// Artificial intelligence of the monster: weights, board evaluation and choice of the move. Original object of 0x4c
// bytes pointed to by 0x002f5948 (0x0015c290); no class name in the RTTI: our names. Fields: weights +0..+0x24, move
// found +0x28, best move +0x2c (x, y) and +0x34 (horizontal), score +0x3c, difficulty +0x44.
#pragma once

#include <array>
#include <vector>

#include "cDice.hpp"
#include "cGridManager.hpp"

namespace wargstone {

// One weight for each entry of LineMatch::totals.
using AiWeights = std::array<int, 10>;

// Values of player 0 used to disturb the score ([Read] 0x0015e920). [Hypothesis] +0x1ae and +0x1b0 are the battles
// fought and won (dynamic difficulty adjustment).
struct AiOpponent {
    bool controlled = false;  // flag +0x10 of player 0
    int total = -1;           // character +0x1ae
    int value = -1;           // character +0x1b0
};

// [Read] 0x0015c300 and 0x0015c368: weights at the start of battle. `spell_costs` has, for each player without control,
// the costs of their spells.
AiWeights InitAiWeights(const std::vector<std::vector<std::array<int, 4>>>& spell_costs, int difficulty, cDice& dice);

// [Read] 0x0015e920: score of a line that starts at row `y`.
int ScoreLine(const LineMatch& line, int y, const AiWeights& weights, int difficulty, const AiOpponent& opponent,
              cDice& dice);

struct BestMove {
    bool found = false;
    int x = 0;
    int y = 0;
    bool horizontal = false;  // true: swap with (x+1, y); false: with (x, y+1)
    int score = -10000;       // value returned by EVALUATE_BOARD (0x001be7e8)
};

// [Read] 0x0015e018: tries every swap (rows 1..8, by columns; the horizontal one first), adds up the scores of the
// lines that form and keeps the first maximum. The result is also the move the monster carries out (0x0015eb30).
BestMove EvaluateBoard(cGridManager grid, const AiWeights& weights, int difficulty, const AiOpponent& opponent,
                       cDice& dice, float wildcard_bonus = 0.0f);

}  // namespace wargstone
