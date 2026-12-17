// Scelta dell'avversario dell'azione rapida (cChooseOpponentMenu, RTTI).
#pragma once

#include <vector>

#include "cSageMenu.hpp"

namespace wargstone {

struct Opponent {
    const MonsterData* monster = nullptr;
    int difficulty = 0;  // 0..4, come [OPPDIFFICULTYn]
};

// [Letta] 0x001051d0: tutti i mostri (senza `MTUT`); un boss solo se l'eroe l'ha già battuto.
std::vector<Opponent> Opponents(const std::vector<MonsterData>& monsters, const SaveHero& hero);

class cChooseOpponentMenu : public cSageMenu {
public:
    void Retext(const TextLibrary& before) override;  // porting
    explicit cChooseOpponentMenu(int hero) : cSageMenu("ChooseOpponentMenu"), hero_(hero) {}
    void OnOpen() override;                     // 0x00103f00
    void OnCommand(int id) override;            // 0x00103ff0
    void OnSelect(int id, int index) override;  // «avversario al tuo livello»

    const Opponent* Chosen() const;

private:
    void Refresh();  // 0x001046d8, 0x00104488

    int hero_, selected_ = -1;
    bool scale_ = true;  // +0x4c
    std::vector<Opponent> opponents_;
};

}  // namespace wargstone
