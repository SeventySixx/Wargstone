// High score ranking: cHiScoreTable and cLocalHiScoreTable (original names, RTTI); methods and fields are ours. Two
// tables of 20 entries of 236 bytes, saved as they are in memory (`Single.pqhiscore`, `Multi.pqhiscore`).
#pragma once

#include <array>
#include <cstddef>
#include <cstdint>
#include <string>
#include <vector>

namespace wargstone {

struct HiScoreEntry {
    std::int32_t score = 0;                              // +4
    std::u16string name, profession, opponent, date;     // +8, +0x48, +0x88, +0xcc (32, 32, 32, 16 characters)
    std::int32_t level = 0;                              // +0xc8
};

// End-of-battle score ([Read] 0x001598c0).
struct ScoreFighter {
    int level = 1, max_life = 0, life = 0;  // +0x54, +0x50, +0x5c
    int spells = 0;                         // cHero::vf10 / cMonster::vf10 ([Hypothesis] spells in use)
};

struct ScoreBattle {
    bool won = false;
    int rounds = 0;      // +0x28 of the turn object
    int steps = 0;       // +0x30 of the same
    int mode = 0;        // game mode; in mode 4 the enemy's level and spells weigh a tenth
    int difficulty = 1;  // 0..2; does not count in mode 4
};

// `enemies`: who is in the other team, in player order. Between 1 and 9999 if won, at least 1 if lost.
std::int32_t BattleScore(const ScoreFighter& hero, const std::vector<ScoreFighter>& enemies, const ScoreBattle& battle);

class cHiScoreTable {
public:
    static constexpr std::size_t kEntries = 20, kEntrySize = 236, kSize = kEntries * kEntrySize;

    const std::vector<HiScoreEntry>& Entries() const { return entries_; }  // from the highest score
    // [Read] 0x001d6a78: enters if the table is not full or if it beats the last entry.
    bool Qualifies(std::int32_t score) const;
    // [Read] 0x001d6580: on a tie whoever was there stays ahead. False if it does not enter.
    bool Add(const HiScoreEntry& entry);

    // The game's 4720-byte block. Load refuses a different length.
    bool Load(const std::vector<std::uint8_t>& data);
    std::vector<std::uint8_t> Save() const;

private:
    std::vector<HiScoreEntry> entries_;
};

}  // namespace wargstone
