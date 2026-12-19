#include "cHiScoreTable.hpp"

#include <algorithm>

namespace wargstone {

namespace {

std::int32_t ReadInt(const std::uint8_t* data) {
    return static_cast<std::int32_t>(data[0] | data[1] << 8 | data[2] << 16 |
                                     static_cast<std::uint32_t>(data[3]) << 24);
}

void WriteInt(std::uint8_t* data, std::int32_t value) {
    for (int i = 0; i < 4; ++i) data[i] = static_cast<std::uint8_t>(static_cast<std::uint32_t>(value) >> (8 * i));
}

std::u16string ReadText(const std::uint8_t* data, std::size_t characters) {
    std::u16string text;
    for (std::size_t i = 0; i < characters; ++i) {
        const char16_t c = static_cast<char16_t>(data[2 * i] | data[2 * i + 1] << 8);
        if (!c) break;
        text.push_back(c);
    }
    return text;
}

// Always leaves the terminator.
void WriteText(std::uint8_t* data, std::size_t characters, const std::u16string& text) {
    for (std::size_t i = 0; i < std::min(text.size(), characters - 1); ++i) {
        data[2 * i] = static_cast<std::uint8_t>(text[i] & 0xff);
        data[2 * i + 1] = static_cast<std::uint8_t>(text[i] >> 8);
    }
}

}  // namespace

std::int32_t BattleScore(const ScoreFighter& hero, const std::vector<ScoreFighter>& enemies, const ScoreBattle& battle) {
    if (!battle.won) return std::max(500 - (hero.max_life - hero.life) + battle.steps * 25, 1);
    int score = (100 - battle.rounds) * 15 + 1000 + battle.steps * 250 - 4 * (hero.max_life - hero.life);
    const bool light = battle.mode == 4;
    for (const ScoreFighter& enemy : enemies) {
        score += enemy.spells * (light ? 10 : 100) + (enemy.level - hero.level) * (light ? 25 : 250) +
                 (enemy.max_life - hero.max_life) * 3 + enemy.level * (light ? 10 : 100);
        if (hero.level < enemy.level) score += 150;
        if (enemy.level < hero.level) score -= 150;
    }
    if (!light) {
        if (battle.difficulty == 0) score /= 3;
        if (battle.difficulty == 1) score = score * 2 / 3;
    }
    return std::clamp(score, 1, 9999);
}

bool cHiScoreTable::Qualifies(std::int32_t score) const {
    return entries_.size() < kEntries || entries_.back().score < score;
}

bool cHiScoreTable::Add(const HiScoreEntry& entry) {
    if (!Qualifies(entry.score)) return false;
    if (entries_.size() == kEntries) entries_.pop_back();
    const auto place = std::find_if(entries_.begin(), entries_.end(),
                                    [&](const HiScoreEntry& other) { return other.score < entry.score; });
    entries_.insert(place, entry);
    return true;
}

bool cHiScoreTable::Load(const std::vector<std::uint8_t>& data) {
    if (data.size() != kSize) return false;
    entries_.clear();
    for (std::size_t i = 0; i < kEntries; ++i) {
        const std::uint8_t* at = data.data() + i * kEntrySize;
        if (!at[0]) continue;
        entries_.push_back({ReadInt(at + 4), ReadText(at + 8, 32), ReadText(at + 0x48, 32), ReadText(at + 0x88, 32),
                            ReadText(at + 0xcc, 16), ReadInt(at + 0xc8)});
    }
    return true;
}

std::vector<std::uint8_t> cHiScoreTable::Save() const {
    std::vector<std::uint8_t> data(kSize, 0);
    for (std::size_t i = 0; i < entries_.size(); ++i) {
        std::uint8_t* at = data.data() + i * kEntrySize;
        const HiScoreEntry& entry = entries_[i];
        at[0] = 1;
        WriteInt(at + 4, entry.score);
        WriteText(at + 8, 32, entry.name);
        WriteText(at + 0x48, 32, entry.profession);
        WriteText(at + 0x88, 32, entry.opponent);
        WriteInt(at + 0xc8, entry.level);
        WriteText(at + 0xcc, 16, entry.date);
    }
    return data;
}

}  // namespace wargstone
