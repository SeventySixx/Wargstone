// The global battle script set by QUEST_BATTLE_CUSTOM. Evidence: docs/public/TECHNICAL_NOTES.md
#pragma once

#include <string>

namespace wargstone {

// Global battle script ([Read] QUEST_BATTLE_CUSTOM 0x001c7320, strings at 0x002fa190..0x002fa1ac): the name of a Lua
// table and of one function per event. An empty name skips the event. Used by the tutorial quests Q0T1 and Q0T2 (the
// only ones in the data). Function of every event: (character), except start_turn (character, turn); gem receives 1 for
// the initial fill and 0 for the incoming gems and returns the gem or a negative value.
struct BattleScript {
    std::string table, start_turn, start_battle, gem, victory, defeat, match4, match5;
};

}  // namespace wargstone
