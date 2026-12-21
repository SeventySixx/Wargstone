// Quests: data (Assets/Quests/*.xml, original class cQuest), availability and record in the save. The Lua scripts that
// advance them are not run yet.
#pragma once

#include <array>
#include <cstdint>
#include <optional>
#include <string>
#include <vector>

#include "BattleSetup.hpp"
#include "HeroSave.hpp"

namespace wargstone {

// A Battle element of the quest: the monster and its changes.
struct QuestBattle {
    std::string monster, name_tag;      // empty name_tag = name of the monster
    std::array<int, 7> skills{};        // Add: extra skills, in the order of +0x34
    int level = 0, life = 0;            // Add
    std::vector<std::string> items, spells;
};

// An empty field sets no condition.
struct QuestData {
    std::string code, name_tag, location;
    int min_level = 0, max_level = 0, repeat = 0;  // repeat: successes after which it disappears; 0 = always
    std::array<std::string, 3> done_quests;
    std::string not_done_quest, not_active_quest;
    std::array<std::string, 2> companions;
    std::string not_companion, item, not_item, award, not_award;
    bool can_abandon = false;
    bool important = false;       // +0x15: at the head of the city's list
    int icon = 0;                 // `Data icon`: img_qbutt0..2 in the city's list
    std::string description_tag;  // text key
    std::vector<QuestBattle> battles;  // in the order of the QUEST_BATTLE index
};

std::optional<QuestData> LoadQuestData(const std::string& path);

// [Read] 0x00166268 (battle of type 1): the monster with the quest's changes; then, if the script asks for it and the
// monster is below the hero's level, it grows up to it.
std::optional<Combatant> QuestOpponent(BattleSetup& setup, const QuestBattle& battle, int hero_level, bool scale);

constexpr std::size_t kActiveQuests = 4;

int QuestTries(const SaveHero& hero, const std::string& code);  // completed, successful or not
int QuestDone(const SaveHero& hero, const std::string& code);   // successful
bool QuestActive(const SaveHero& hero, const std::string& code);

// [Read] 0x0019fda8: does the city `location` offer the quest? With ignore_min_level (the city's list) those of too
// high a level appear too. The defect of `not_award` is reproduced (docs/public/TECHNICAL_NOTES.md).
bool QuestAvailable(const QuestData& quest, const SaveHero& hero, const std::string& location, bool ignore_min_level = false);

// [Read] 0x00193530: the quest joins those in progress (at most 4).
bool AcceptQuest(SaveHero& hero, const std::string& code);
// [Read] 0x00193908 (success) and 0x00193780 (abandonment): it leaves those in progress and is counted in the record.
void FinishQuest(SaveHero& hero, const std::string& code, bool success);

// [Read] 0x00187cd0 / 0x00187c68: the QUEST_SAVE_INT values, in a row for the quests in progress: one byte, or 0xff and
// four bytes for values of 255 and above.
std::vector<std::int32_t> ReadQuestState(const SaveHero& hero, std::size_t count);
bool WriteQuestState(SaveHero& hero, const std::vector<std::int32_t>& values);

}  // namespace wargstone
