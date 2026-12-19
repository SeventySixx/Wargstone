// A whole battle with the reconstructed code: grid, turns, rewards, spells, effects and monster. It is not the
// reconstruction of an original function: it reproduces the order of the cGridManager states (+0x348) without
// animations. The choices not read in the game are marked [Hypothesis].
#pragma once

#include <cstdint>
#include <functional>
#include <string>
#include <vector>

#include "GameData.hpp"
#include "MonsterAI.hpp"
#include "ScriptHost.hpp"
#include "Spells.hpp"
#include "TurnOrder.hpp"

namespace wargstone {

// Move of whoever has the turn. Coordinates as in the scripts: x and y from 1 to 8, y = 1 at the top.
struct Action {
    int slot = -1;  // spell to cast; -1 = swap
    int x1 = 0, y1 = 0, x2 = 0, y2 = 0;
    // Target of the spell: GET_INPUT_DATA(0) and (1). [Read] from the monster scripts: grid (x, y), row (y), column
    // (x).
    int input0 = 0, input1 = 0;
};

// The intermediate steps of a move, for whoever wants to show it: our program needs them, the game does not have them.
enum class BattleStep {
    Swapped,  // gems swapped, before the fall
    Cast,     // spell carried out, before the fall
    Cleared,  // lines removed and rewards given
    Fallen,   // gems fallen and new ones in (also the initial or redone board)
    Settled,  // move finished: turn passed
    Drained,  // no possible move: mana reset and board empty, before redoing it
    Refused   // swap that forms no lines: the gems go back to their places
};

// The rewards of a line, for whoever wants to show them: its cells (x, y) and the "+N".
struct LineGain {
    std::vector<std::pair<int, int>> cells;
    std::array<int, 7> shown{};
    bool wildcard = false;  // the lucky roll left a wildcard: "Wildcard!" text
};

class BattleLoop {
public:
    // The fighters must have index 0 (hero) and 1 (monster) and be already prepared (BattleSetup). `difficulty` is
    // field +0x44 of the monster's intelligence (1 in the observed game).
    BattleLoop(ScriptHost& scripts, const SpellTable& spells, Combatant& hero, Combatant& monster, std::uint32_t seed,
               int difficulty = 1);
    ~BattleLoop();
    BattleLoop(const BattleLoop&) = delete;
    BattleLoop& operator=(const BattleLoop&) = delete;

    // Fills the board, runs OnStartBattle and chooses who starts. Port: `first` (0 or 1) forces it.
    void Start(int first = -1);
    bool Over() const { return turns_.game_over; }
    int Current() const { return turns_.Current(); }
    int Turn() const { return turns_.round; }
    const cGridManager& grid() const { return grid_; }
    // Valid once the battle is over: the reward, and what the hero collected on the board during the battle.
    const Reward& reward() const { return reward_; }
    int battle_gold() const { return battle_gold_; }
    int battle_xp() const { return battle_xp_; }
    cGridManager& grid() { return grid_; }
    // The lines of the last Cleared step.
    const std::vector<LineGain>& gains() const { return gains_; }
    int resisted_element() const { return resisted_element_; }  // of the last resisted spell, 1..4

    // Can the player on turn cast the slot now?
    bool CanCast(int slot);
    // The game's choice for whoever has the turn: a spell or else the best swap.
    Action Suggest();
    // Port: the swap to suggest to whoever has the turn, with the criterion of the monster at maximum difficulty and
    // the weights of their spells. It does not touch the game's dice; `score` stays -10000 if there is no move at all.
    BestMove Hint();
    // Carries out the move and everything that follows up to the next turn. false if the move is not allowed.
    bool Play(const Action& action);
    // [Read] 0x001110a0: when the time runs out the turn passes without moves.
    void Pass();

    // For the comparison with the game (tests/replay_battle.cpp): restarts mid-battle from a given state, with the
    // fighters already set up; the dice can be overwritten.
    void Resume(const cGridManager& grid, const TurnOrder& turns, const std::vector<Participant>& players,
                const RewardFlags& flags);
    const TurnOrder& turns() const { return turns_; }
    cDice& grid_dice() { return grid_dice_; }
    cDice& chance_dice() { return chance_dice_; }
    cDice& resist_dice() { return resist_dice_; }

    // Called at every step, with the board and the fighters already updated.
    void SetWatcher(std::function<void(BattleStep)> watcher) { watcher_ = std::move(watcher); }

    // Messages about what happens.
    void SetLog(std::function<void(const std::string&)> log) { log_ = std::move(log); }

private:
    Combatant& Active() { return *combatants_[turns_.Current()]; }
    Combatant& Other() { return *combatants_[1 - turns_.Current()]; }
    void Resolve();
    void ResolveMatches(const std::vector<Match>& matches);
    void Fall();
    void Refill();
    void NewBoard();
    void Drain();
    bool CheckOver();
    void Finish();
    void ToScripts();
    void FromScripts();
    void Report();
    void Log(const std::string& text) {
        if (log_) log_(text);
    }

    ScriptHost& scripts_;
    const SpellTable& spells_;
    Combatant* combatants_[2];
    cGridManager grid_;
    IncomingGems queue_{};  // +0x248
    cDice grid_dice_, chance_dice_, resist_dice_, ai_dice_, reward_dice_;
    Reward reward_;
    int battle_gold_ = 0, battle_xp_ = 0;  // initial values while the battle is in progress (record +0x1c, +0x20)
    bool finished_ = false;
    int difficulty_;
    AiWeights weights_{};
    TurnOrder turns_;
    std::vector<Participant> players_;
    Battle battle_;
    int consecutive_ = 0;  // +0x3ac
    std::vector<LineGain> gains_;
    int resisted_element_ = 0;
    int shown_life_[2] = {0, 0};
    std::function<void(const std::string&)> log_;
    void Step(BattleStep step) {
        if (watcher_) watcher_(step);
    }
    std::function<void(BattleStep)> watcher_;
};

}  // namespace wargstone
