// Main menu (cMainMenu, RTTI).
#pragma once

#include "cSageMenu.hpp"

namespace wargstone {

class cMainMenu : public cSageMenu {
public:
    cMainMenu() : cSageMenu("MainMenu") {}
    // [Read] 0x00132440 (table at 0x002d8300).
    void OnCommand(int id) override;
};

}  // namespace wargstone
