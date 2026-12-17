// Pausa (cPauseMenu, RTTI).
#pragma once

#include "cSageMenu.hpp"

namespace wargstone {

class cPauseMenu : public cSageMenu {
public:
    void Retext(const TextLibrary&) override { OnOpen(); }  // porting
    cPauseMenu() : cSageMenu("PauseMenu") {}
    void OnOpen() override;           // 0x0013dda0
    void OnCommand(int id) override;  // 0x0013d9d8

private:
    bool InBattle();
};

}  // namespace wargstone
