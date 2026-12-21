// cGridManager (original class name, RTTI) - grid, compatibility, lines and random gems. Reconstructed method and field
// names; the gem names come from the scripts (GEM_*).
// Evidence: docs/public/TECHNICAL_NOTES.md
#pragma once

#include <array>
#include <cstdint>
#include <functional>
#include <optional>
#include <utility>
#include <vector>

#include "cDice.hpp"

namespace wargstone {

// The steps of a move in the games without opponent, for whoever wants to show it: swap, lines removed, fall.
enum class BoardStep { Swapped, Cleared, Fallen };
using BoardObserver = std::function<void(BoardStep)>;

// What a trial announces on screen in a step ([Read] the creators of the messages: 0x001ac2d8, 0x001ab6d8, 0x00154a98,
// 0x0012e830). For the long lines (x, y) is the middle cell.
struct BoardNote {
    enum class Kind { LongLine, HeroicEffort, Category, Hammer };
    Kind kind;
    int x = 0, y = 0, length = 0;
};

enum class Gem : std::int32_t {
    Empty = 0,
    Earth = 1,
    Fire = 2,
    Air = 3,
    Water = 4,
    Skull = 5,
    Star = 6,
    Gold = 7,
    WildcardX2 = 8,
    WildcardX3 = 9,
    WildcardX4 = 10,
    WildcardX5 = 11,
    WildcardX6 = 12,
    WildcardX7 = 13,  // value from the code (×7); not seen in the scripts
    WildcardX8 = 14,  // value from the code (×8); not seen in the scripts
    RedSkull = 15,
    Scroll = 16,      // scroll of the spell study (our name)
    Hammer = 17,      // hammers and anvils of the forge (our name)
};

constexpr bool IsMana(Gem gem) { return gem >= Gem::Earth && gem <= Gem::Water; }
// [Read] 0x001aba90
constexpr bool IsWildcard(Gem gem) { return gem >= Gem::WildcardX2 && gem <= Gem::WildcardX8; }
// [Verified] 0x001aba00 (in the line cases observed in game)
bool Compatible(Gem a, Gem b);

struct LineMatch {
    int length = 0;
    // Counters per entry, already multiplied. Indices: 0-3 mana, 4 skulls, 5 gold, 6 stars,
    // 7 red skulls present, 8 gem 16, 9 gem 17.
    std::array<int, 10> totals{};
    std::vector<std::pair<int, int>> red_skulls;  // positions (x, y)
    int multiplier = 1;
};

struct Match {
    int x = 0;
    int y = 0;
    bool horizontal = false;
    LineMatch line;
};

// Queue of the incoming gems (+0x248), index [x*8 + i]: position 7 enters first.
using IncomingGems = std::array<Gem, 64>;

class cGridManager {
public:
    static constexpr int kWidth = 8;
    static constexpr int kRows = 9;  // the scripts use rows 1-8

    // [Read] 0x001bf008 / 0x001c16c0: here x starts from 0 (Lua passes x+1).
    Gem at(int x, int y) const { return cells_.at(x).at(y); }
    void set(int x, int y, Gem gem) { cells_.at(x).at(y) = gem; }

    // [Verified] 0x001abad8 and 0x001ac118 (bonus for wildcards only [Read]): line of at least 3 gems starting at (x,
    // y). wildcard_bonus is the percentage BonusCurve(skill 5) of the character, used only if the
    // line contains a wildcard. [Hypothesis] the floating point rounding matches the PS2 FPU.
    std::optional<LineMatch> MatchLine(int x, int y, bool horizontal, float wildcard_bonus = 0.0f) const;

    // [Read] 0x001a95a8 (DESTROY_GEM): group of a single cell, to be resolved like a line.
    Match SingleGem(int x, int y) const;

    // Part 2. Status: [Hypothesis] where not stated; the conditions of modes 5 and 6 are not reconstructed.

    // [Hypothesis] 0x001aa6f8: rows 1-8, from the left, horizontal before vertical.
    std::vector<Match> FindMatches(float wildcard_bonus = 0.0f) const;

    // [Read] 0x001ad768: swaps two cells (adjacency is checked elsewhere).
    void Swap(int x1, int y1, int x2, int y2) { std::swap(cells_.at(x1).at(y1), cells_.at(x2).at(y2)); }
    // [Hypothesis] 0x0015c7b8: the swap is legal if after it any line exists.
    bool IsLegalMove(int x1, int y1, int x2, int y2) const;
    // [Hypothesis] that 0x0015e018 uses the same criterion on the adjacent pairs.
    bool HasLegalMove() const;

    // [Hypothesis] 0x001ac2d8, normal battle: empties the lines in the given order; from 5 gems up it puts a random
    // wildcard in the third cell. Returns true if an extra turn is due
    // (line of at least 4). The two rules depend on flag +0x389, here assumed on.
    // [Verified] 0x001acd38 (two cases): the matched red skulls explode, emptying the
    // 3x3 square (rows 1-8) except the cells belonging to lines; the red skulls hit
    // explode in turn ([Read]). The rewards of the destroyed gems are not reconstructed.
    // exploded, if provided, receives the gems destroyed by the red skulls.
    // long_lines = flag +0x389 ([Read] 0x001ac2d8, SET_45_PATTERN_ENABLED): off, lines of 4 and 5 give no extra turn
    // and no gem in the centre.
    bool RemoveMatches(const std::vector<Match>& matches, cDice& dice, std::vector<Gem>* exploded = nullptr,
                       bool long_lines = true);

    // The two parts of RemoveMatches for the resolution with rewards, which in the game happens one line at a time:
    // cells of the line (and possible wildcard from 5), rewards, then the explosion. [Verified] in the game: during the
    // rewards the gems next to the red skulls are still on the board, and an item can change them.
    void ClearLine(const Match& match, cDice& dice, bool long_lines = true);
    struct Caught {
        int x, y;
        Gem gem;
    };
    // [Read] 0x001acd38 (entry 7): empties together the cells in the 3x3 squares of the red skulls, except those of the
    // lines of the step, and returns them in reward order. The red skulls among these explode when rewarded.
    std::vector<Caught> Blast(const std::vector<std::pair<int, int>>& red_skulls, const std::vector<Match>& matches);

    // [Read] 0x001ad308..0x001ad460: random wildcard of a line below 5, in cell length/2 of the line if it is empty
    // (after the removal). [Verified] in the game (position). true if placed.
    bool PlaceChanceWildcard(const Match& match, cDice& dice);

    // [Read] 0x001a92d8 (used by TUTORIAL_GAME_SET_GEMS, 0x001c3948): gem of a character of the text. '*' star,
    // '2'..'8' wildcard ×2..×8, 'B' water, 'G' earth, 'O' gold, 'R' fire, 'S' skull, 'X' red skull, 'Y' air; any other
    // character (also the end of the text) leaves the cell empty.
    static Gem GemFromTutorialChar(char c);
    // [Read] 0x001a92d8: writes row y = index + 1 (index 0..7) with one character per column x = 0..7. A shorter text
    // gives empty cells; [Hypothesis] past the end the original reads undefined data.
    void SetTutorialRow(int index, const std::string& text);
    // [Read] 0x001ac2d8 (first loop, 0x001a97a8): the rewards are applied line by line and each one empties its own
    // cells first. [Verified] in the game: in overlapping lines the random wildcard of the first is erased by the
    // second. Call it before the rewards of each line.
    void ClearMatchCells(const Match& match);

    // [Verified] 0x001aa438: the gems fall towards row 8 and others enter from the queue until rows 1-8 are full. The
    // animations are not reproduced.
    void Settle(IncomingGems& incoming);

private:
    using Marks = std::array<std::array<bool, kRows>, kWidth>;
    void Explode(const std::vector<std::pair<int, int>>& red_skulls, const Marks& matched,
                 std::vector<Gem>* exploded);

    std::array<std::array<Gem, kRows>, kWidth> cells_{};
};

// [Read] 0x001a8408 and 0x001a8570: if the global battle script (QUEST_BATTLE_CUSTOM, fifth string) defines a function
// for the gems, it is called before drawing ([Read] 0x001bb468): argument 1 for the initial fill, 0 for the incoming
// gems; a result greater than or equal to 0 is the gem and nothing is drawn from the board die. Negative value = no
// replacement. Empty = no script.
using GemSource = std::function<int(bool initial)>;
void SetGemSource(GemSource source);

// [Read] 0x001a84f0
Gem RandomWildcard(cDice& dice);
// [Read] 0x001a8408 without the script replacement (0x001bb468).
Gem RandomInitialGem(cDice& dice);
// [Verified] 0x001a8570 (thresholds, normal mode) without the script replacement. mode_five: field +0x1c of the
// singleton of 0x00165ab8 equal to 5.
Gem RandomIncomingGem(cDice& dice, bool mode_five);

// [Read] 0x001a8ac0: initial 8x8 block without lines of three, with the layout of
// IncomingGems (index x*8+i); going down, position i ends up in row i+1.
std::array<Gem, 64> MakeInitialGems(cDice& dice);

// [Hypothesis] 0x001a8d50: regenerates the whole queue, by position and then by column.
IncomingGems MakeIncomingGems(cDice& dice, bool mode_five = false);

}  // namespace wargstone
