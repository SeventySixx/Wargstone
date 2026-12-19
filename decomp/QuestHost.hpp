// Runs the Lua script of a quest: engine events (0x001a0368) and QUEST_* functions. The name is ours. What in the game
// opens a screen becomes a request, which the caller serves in order.
#pragma once

#include <deque>
#include <optional>
#include <string>
#include <vector>

#include "BattleScript.hpp"
#include "HeroSave.hpp"
#include "QuestWorld.hpp"
#include "Shop.hpp"
#include "TextLibrary.hpp"
#include "cDice.hpp"

struct lua_State;

namespace wargstone {

enum class QuestRequestKind { Conversation, Battle, Message, RewardMenu, CompanionMessage, Move, Cutscene, Credits, Tutorial };

struct QuestRequest {
    QuestRequestKind kind = QuestRequestKind::Message;
    std::string file;      // conversation
    std::string title, text;
    std::string location;  // conversation, message
    std::string callback;  // script function called on closing (reward menu, message)
    int battle = 0;        // index of the quest's Battle element
    bool scale = false;    // the monster rises to the hero's level, if it is lower
    bool capture = false;
    BattleScript script;   // QUEST_BATTLE_CUSTOM; empty table = none
    std::string companion;
};

// What the scripts need besides the hero. Everything is optional.
struct QuestContext {
    const TextLibrary* texts = nullptr;
    std::string script_dir;  // "analysis/lua_src/Assets": constants, common functions and reward scripts
    EncounterTable encounters;
    ItemTable items;  // to wear the received items at once
    unsigned seed = 1;
    std::optional<ProfessionData> profession;  // the hero's: to level up
    bool tutorials = false;                    // TUTORIAL_ACTIVE
};

// An entry of the reward screen; `code` applies to awards and items.
struct QuestReward {
    enum class Kind { Gold, Experience, Award, Item };
    Kind kind = Kind::Gold;
    std::string code;
};

class QuestHost {
public:
    QuestHost(SaveHero& hero, const QuestContext& context);
    ~QuestHost();
    QuestHost(const QuestHost&) = delete;
    QuestHost& operator=(const QuestHost&) = delete;

    // Loads the script (decompiled source, not versioned) of quest `code`.
    bool Load(const std::string& code, const std::string& source_path);

    void Begin();                                                // OnBegin
    // OnLoad: reads the `QUEST_LOAD_INT` values from the stream of all quests, starting at `cursor`, and advances it.
    void Restore(const std::vector<int>& stream, std::size_t& cursor);
    void Restore(int value);                                     // OnLoad with a single value
    std::vector<int> State();                                    // OnSave: the `QUEST_SAVE_INT` values, in order
    std::size_t consumed() const { return consumed_; }           // values read by the last Restore
    std::string Action(const std::string& location);             // OnQueryAction: empty = nothing to do here
    void Execute(const std::string& location);                   // OnExecuteAction
    void CompleteAction(const std::string& location, bool won);  // OnCompleteAction
    void EnterLocation(const std::string& location);             // OnEnterLocation
    bool ResumePart();  // to be called when no requests are left: the part of QUEST_COMPLETE_PART
    std::string ProgressText();                                  // OnQueryProgress
    int Percentage();                                            // OnQueryPercentage
    int Difficulty();                                            // OnQueryDifficulty, 0..4
    void CancelAction(const std::string& location);              // OnCancelAction
    void Callback(const std::string& function);                  // scriptcall of the conversations and menus

    bool completed() const { return completed_; }
    bool abandoned() const { return abandoned_; }
    int reward_xp() const { return reward_xp_; }
    int reward_gold() const { return reward_gold_; }
    int levels_gained() const { return levels_gained_; }
    // In the order in which the script gave them ([Verified in game]: in the first quest the item then the experience).
    const std::vector<QuestReward>& rewards() const { return rewards_; }

    // The encounters on the roads use the same QUEST_* functions. Calls a function of the encounter's script and
    // returns: the number returned, or for OnComplete 1 = go on, -1 = turn back.
    int CallEncounter(const std::string& code, const char* function, std::optional<int> argument);
    const std::string& encounter_monster() const { return encounter_monster_; }
    bool encounter_scale() const { return encounter_scale_; }  // the monster rises to the hero's level
    void EncounterBattle(const std::string& monster, bool scale) {
        encounter_monster_ = monster;
        encounter_scale_ = scale;
    }
    void EncounterChoice(int choice) { encounter_choice_ = choice; }
    std::deque<QuestRequest>& requests() { return requests_; }
    const std::string& error() const { return error_; }

    // For the QUEST_* functions.
    SaveHero& hero() { return hero_; }
    const QuestContext& context() const { return context_; }
    cDice& dice() { return dice_; }
    void Complete(const std::string& code);
    void Abandon(const std::string& code);
    void AddAward(const std::string& code);
    void RewardXp(int value);
    void RewardGold(int value);
    void RewardItem(const std::string& code) { rewards_.push_back({QuestReward::Kind::Item, code}); }
    void Store(int value) { stored_.push_back(value); }
    int loaded() {
        if (!stream_ || *cursor_ >= stream_->size()) return 0;
        ++consumed_;
        return (*stream_)[(*cursor_)++];
    }

private:
    bool Call(const char* function, const std::vector<std::string>& strings, std::optional<int> number, int results);
    bool RunFile(const std::string& path, const std::string& name);
    void CallObject(const std::string& object, const char* function);
    int ModifyReward(const char* function, int value);  // the worn items

    lua_State* state_;
    SaveHero& hero_;
    QuestContext context_;
    cDice dice_;
    std::string code_, error_;
    std::deque<QuestRequest> requests_;
    void Listed(QuestReward::Kind kind);  // gold and experience have a single line
    std::vector<QuestReward> rewards_;
    int reward_xp_ = 0, reward_gold_ = 0, levels_gained_ = 0;
    std::vector<int> stored_;
    const std::vector<int>* stream_ = nullptr;  // stream read by Restore
    std::size_t* cursor_ = nullptr;
    std::size_t consumed_ = 0;
    bool completed_ = false, abandoned_ = false;
    std::string encounter_monster_;
    bool encounter_scale_ = false;
    int encounter_choice_ = 0;
};

}  // namespace wargstone
