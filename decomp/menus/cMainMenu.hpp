// Menu principale (cMainMenu, RTTI).
#pragma once

#include "cSageMenu.hpp"

namespace wargstone {

class cMainMenu : public cSageMenu {
public:
    cMainMenu() : cSageMenu("MainMenu") {}
    // [Letta] 0x00132440 (tabella a 0x002d8300).
    void OnCommand(int id) override;
};

}  // namespace wargstone
