// End of battle (cVictoryMenu) and records (cHiScoreMenu); original names, RTTI.
#pragma once

#include <optional>

#include "cSageMenu.hpp"

namespace wargstone {

// The summary prepared by whoever ran the battle.
struct BattleSummary {
    enum class Outcome { Defeat, Victory, Draw, Player1Wins, Player2Wins };
    Outcome outcome = Outcome::Victory;
    bool multiplayer = false;
    int gold = 0, xp = 0;              // collected on the board
    int other_gold = 0, other_xp = 0;  // those of the other player (multiplayer)
    int victory_gold = 0, victory_xp = 0;
    int cunning_gold = 0, cunning_xp = 0;
    int cunning = 0;                   // the skill, quoted in the message
    bool level_up = false;
    std::optional<int> score;
    bool new_record = false;
    bool ranked = false;  // the battle enters the ranking: the "Records" button is offered
};

class cVictoryMenu : public cSageMenu {
public:
    void Retext(const TextLibrary&) override { OnOpen(); }  // port
    cVictoryMenu(int hero, BattleSummary summary)
        : cSageMenu("VictoryMenu"), hero_(hero), summary_(summary) {}
    void OnOpen() override;           // 0x00159ca0
    void OnCommand(int id) override;  // 0x0015b170

private:
    int hero_;
    BattleSummary summary_;
};

class cHiScoreMenu : public cSageMenu {
public:
    void Retext(const TextLibrary&) override { OnOpen(); }  // port
    cHiScoreMenu() : cSageMenu("HiScoreMenu") {}
    void OnOpen() override;           // 0x001d5518
    void OnCommand(int id) override;  // 0x001d6368
};

}  // namespace wargstone
