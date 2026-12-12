// La Cittadella (cCityMenu, RTTI).
#pragma once

#include <vector>

#include "../Citadel.hpp"
#include "cSageMenu.hpp"

namespace wargstone {

class cCityMenu : public cSageMenu {
public:
    explicit cCityMenu(int hero) : cSageMenu("CityMenu"), hero_(hero) {}
    void OnOpen() override;           // 0x001058f0
    void OnCommand(int id) override;  // 0x001059c0
    void OnFocusBack() override { Refresh(); }

private:
    void Refresh();  // 0x001067d0, 0x00106680, 0x00106db8, 0x00106fb8
    SaveHero& Hero();

    int hero_;
    std::vector<Building> offered_;  // edificio di ciascun pulsante `butt_build`
};

}  // namespace wargstone
