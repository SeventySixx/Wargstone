// Hero save on the memory card (file BESLES-54995): reading and writing of the record.
#pragma once

#include <array>
#include <cstdint>
#include <optional>
#include <string>
#include <vector>

#include "BattleSetup.hpp"
#include "HeroProgress.hpp"

namespace wargstone {

// 8-byte entry: 4-character code and a value, whose meaning depends on the list.
struct SaveEntry {
    std::string code;
    std::uint32_t value = 0;
};

template <std::size_t N>
using SaveBytes = std::array<std::uint8_t, N>;

// The fields in writing order ([Read] 0x0018e540; cHero offsets in the comments).
struct SaveHero {
    std::uint32_t version = 0x10004;
    SaveBytes<8> id{};                  // +0xb8
    std::u16string name, portrait;      // +4, +8
    std::int32_t portrait_variant = 0;  // +0xc
    std::array<std::int32_t, 7> skills{};  // +0x34
    std::int32_t max_life = 0, level = 1, xp = 0, life = 0;  // +0x50..+0x5c
    std::array<std::int32_t, 4> mana{};                      // +0x60
    std::string profession;                                  // +0x1a8
    std::int16_t profession_index = 0;                       // +0x1ac
    std::int32_t gold = 0;                                   // +0x80
    std::int16_t battles = 0, wins = 0, unknown_1b2 = 0, skill_points = 0;  // +0x1ae..+0x1b4
    std::vector<ClassSpell> class_spells;                    // +0xd0
    std::vector<SaveEntry> monster_record;  // +0x100: monster; battles (low 16 bits), wins (high)
    std::vector<SaveEntry> inventory;       // +0xe0: item; 1 = worn
    std::vector<SaveEntry> quests;          // +0xf0: quests
    std::vector<SaveBytes<12>> places;      // +0x110: cities and map points
    std::string location;                   // +0x1b8: where they are
    SaveBytes<9> last_part{};             // +0x1e0: quest, place, QUEST_COMPLETE_PART number
    std::vector<SaveBytes<8>> active_quests;  // +0x1bc, +0x1c0
    SaveBytes<28> quest_state{};              // +0x227, only if there are active quests
    std::vector<SaveBytes<20>> ruins, more_ruins;  // +0x1f4, +0x204
    std::string last_encounter;                    // +0x1ec
    std::uint8_t unknown_1f0 = 0;
    std::vector<std::string> encounters;  // +0x214
    std::vector<SaveEntry> captured;      // +0x120: monsters held prisoner
    std::vector<SaveEntry> mounts;        // +0x130: monster, level of the mount
    std::int32_t mount = -1;              // +0x1a0: index in mounts
    std::vector<std::string> awards;      // +0x140
    std::vector<SaveEntry> rumors;        // +0x150
    SaveBytes<9> buildings{};             // +0x190: citadel buildings; [0] the Dungeon, [3] the Forge
    std::int32_t date = 0;  // +0x19c: read by QUEST_GET_DATE
    std::vector<SaveEntry> companions;     // +0x160
    std::vector<std::string> runes;  // +0x170: runes for the forge
    std::vector<SaveBytes<50>> messages;   // +0x180: warnings already shown
    std::uint8_t unknown_1a4 = 0;
    std::int32_t skill_purchases = 0;  // +0x248: skills bought at the Temple

    // The hero ready for battle (mount, worn items, companions, spells in the slots).
    HeroSetup Setup() const;
    // [Read] 0x00189f30: with the Dungeon and at least 3 wins you can capture a monster that is not a boss or a city
    // and is not already a prisoner or a mount.
    bool CanCapture(const MonsterData& monster) const;
    // [Read] 0x00102a68: after the board is cleared it becomes a mount (level 1) or a prisoner.
    void AddCaptured(const MonsterData& monster);
    // The spells the prisoners can teach and the hero does not have yet (cSelectSpellMenu).
    std::vector<std::string> Studiable(const std::vector<MonsterData>& prisoners) const;
    // [Read] 0x00153398 and 0x0018a498: after a successful study the entry is unlocked, with source 2, and enters the
    // slots if there are fewer than 6.
    void Learn(const std::string& code);
    // [Read] 0x0018b518: the created item goes into the inventory, if not already there. [Hypothesis] not worn.
    void AddItem(const std::string& code);
    HeroProgress Progress() const;
    // [Read] 0x00189d98: levels up while the experience is enough (+4 skill points and class spells) and resets field
    // +0x1a4. Returns the levels gained.
    int LevelUp(const ProfessionData& profession);
};

// nullopt if the record is truncated or does not end where it should.
std::optional<SaveHero> ParseHero(const std::vector<std::uint8_t>& record);
std::vector<std::uint8_t> WriteHero(const SaveHero& hero);

// CRC-32 (reflected polynomial 0xedb88320), used by the save file.
std::uint32_t Crc32(const std::uint8_t* data, std::size_t size);

// The file with those heroes in the ten blocks, in the given order, with header and CRC recomputed. The settings (first
// block) come from `original`; with `original` empty or invalid they stay zero. nullopt if there are more than ten
// heroes or a record does not fit in the block. [Hypothesis] the block name is the hero's name.
std::optional<std::vector<std::uint8_t>> BuildSaveFile(const std::vector<std::uint8_t>& original,
                                                       const std::vector<SaveHero>& heroes,
                                                       const std::vector<std::uint8_t>& records = {});

// [Verified] the table of the single player records is in the first block, here: 4720 bytes (cHiScoreTable). With
// `records` of another length BuildSaveFile leaves the one that was there.
constexpr std::size_t kSaveRecordsAt = 228, kSaveRecordsSize = 4720;

// The (raw) records of the heroes in the file; nullopt if header or CRC do not match. [Verified] header: 0x3f3, CRC-32
// and length of what follows; then 11 blocks (bytes used, 32-character name, 0x2000 bytes): the first is the settings,
// the other ten the heroes.
std::optional<std::vector<std::vector<std::uint8_t>>> ReadSaveRecords(const std::string& path);

}  // namespace wargstone
