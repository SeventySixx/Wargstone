// Fine della battaglia (cVictoryMenu) e record (cHiScoreMenu); nomi originali, RTTI.
#pragma once

#include <optional>

#include "cSageMenu.hpp"

namespace wargstone {

// Il riassunto preparato da chi ha condotto la battaglia.
struct BattleSummary {
    enum class Outcome { Defeat, Victory, Draw, Player1Wins, Player2Wins };
    Outcome outcome = Outcome::Victory;
    bool multiplayer = false;
    int gold = 0, xp = 0;              // raccolti sul tabellone
    int other_gold = 0, other_xp = 0;  // quelli dell'altro giocatore (multigiocatore)
    int victory_gold = 0, victory_xp = 0;
    int cunning_gold = 0, cunning_xp = 0;
    int cunning = 0;                   // l'abilità, citata nel messaggio
    bool level_up = false;
    std::optional<int> score;
    bool new_record = false;
    bool ranked = false;  // la battaglia va in classifica: si offre il pulsante «Record»
};

class cVictoryMenu : public cSageMenu {
public:
    void Retext(const TextLibrary&) override { OnOpen(); }  // porting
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
    void Retext(const TextLibrary&) override { OnOpen(); }  // porting
    cHiScoreMenu() : cSageMenu("HiScoreMenu") {}
    void OnOpen() override;           // 0x001d5518
    void OnCommand(int id) override;  // 0x001d6368
};

}  // namespace wargstone
