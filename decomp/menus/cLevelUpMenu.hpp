// Spesa dei punti abilità (cLevelUpMenu) e il Tempio della cittadella (cBuyStatsMenu); nomi originali, RTTI.
#pragma once

#include <array>

#include "cSageMenu.hpp"

namespace wargstone {

class cLevelUpMenu : public cSageMenu {
public:
    void Retext(const TextLibrary& before) override;  // porting
    explicit cLevelUpMenu(int hero) : cSageMenu("LevelUpMenu"), hero_(hero) {}
    void OnOpen() override;           // 0x0012fe68
    void OnCommand(int id) override;  // 0x00130030
    int hero() const { return hero_; }

private:
    void Refresh();  // 0x001307c8

    int hero_;
    std::array<int, 7> start_{};  // non si scende sotto i valori di apertura
};

class cBuyStatsMenu : public cSageMenu {
public:
    void Retext(const TextLibrary& before) override;  // porting
    explicit cBuyStatsMenu(int hero) : cSageMenu("BuyStatsMenu"), hero_(hero) {}
    void OnOpen() override;           // 0x001002b8
    void OnCommand(int id) override;  // 0x001003b8
    int hero() const { return hero_; }

private:
    void Refresh();  // 0x00100838

    int hero_;
};

}  // namespace wargstone
