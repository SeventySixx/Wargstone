// Choice of the opponent of the quick action (cChooseOpponentMenu, RTTI).
#pragma once

#include <vector>

#include "cSageMenu.hpp"

namespace wargstone {

struct Opponent {
    const MonsterData* monster = nullptr;
    int difficulty = 0;  // 0..4, like [OPPDIFFICULTYn]
};

// [Read] 0x001051d0: all the monsters (without `MTUT`); a boss only if the hero has already beaten it.
std::vector<Opponent> Opponents(const std::vector<MonsterData>& monsters, const SaveHero& hero);

class cChooseOpponentMenu : public cSageMenu {
public:
    void Retext(const TextLibrary& before) override;  // port
    explicit cChooseOpponentMenu(int hero) : cSageMenu("ChooseOpponentMenu"), hero_(hero) {}
    void OnOpen() override;                     // 0x00103f00
    void OnCommand(int id) override;            // 0x00103ff0
    void OnSelect(int id, int index) override;  // "opponent at your level"

    const Opponent* Chosen() const;

private:
    void Refresh();  // 0x001046d8, 0x00104488

    int hero_, selected_ = -1;
    bool scale_ = true;  // +0x4c
    std::vector<Opponent> opponents_;
};

}  // namespace wargstone
