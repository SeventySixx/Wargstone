// "Single player": choice of the hero and of what to do (cSinglePlayerMenu, RTTI).
#pragma once

#include "cSageMenu.hpp"

namespace wargstone {

// [Read] cCityMenu and 0x001513d8: the Citadel opens outside the cities or in a conquered city.
bool CanEnterCitadel(const SaveHero& hero);

class cSinglePlayerMenu : public cSageMenu {
public:
    void Retext(const TextLibrary& before) override;  // port
    cSinglePlayerMenu() : cSageMenu("SinglePlayerMenu") {}

    // [Read] 0x00150c60: opens the screen; without heroes it also opens the creation.
    static void OpenOn(cMenuStack& stack);

    void OnOpen() override;                       // 0x00150ef0
    void OnCommand(int id) override;              // 0x001513d8
    void OnSelect(int id, int index) override;    // 0x00151f00
    void OnFocusBack() override;

    int Hero() const { return hero_; }

private:
    void Select(int hero);  // 0x00152238

    int hero_ = -1;
};

}  // namespace wargstone
