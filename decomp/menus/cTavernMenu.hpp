// Le voci della Taverna (cTavernMenu) e il negozio (cShopMenu); nomi originali, RTTI.
#pragma once

#include <string>
#include <vector>

#include "cSageMenu.hpp"

namespace wargstone {

class cTavernMenu : public cSageMenu {
public:
    void Retext(const TextLibrary&) override { Refresh(); }  // porting
    static constexpr int kRows = 7;
    cTavernMenu(int hero, std::string place) : cSageMenu("TavernMenu"), hero_(hero), place_(std::move(place)) {}
    void OnOpen() override;                     // 0x001586a0
    void OnCommand(int id) override;            // 0x001586e8
    void OnSelect(int id, int index) override;  // 0x001588f8: barra di scorrimento

    const std::vector<const Rumor*>& Rows() const { return rows_; }  // dalla meno cara
    int First() const { return first_; }  // prima riga mostrata

private:
    void Refresh();  // 0x00158ac0, 0x00159010

    int hero_, first_ = 0;
    std::string place_;
    std::vector<const Rumor*> rows_;
};

class cShopMenu : public cSageMenu {
public:
    void Retext(const TextLibrary&) override { Refresh(); }  // porting
    static constexpr int kRows = 10;
    explicit cShopMenu(int hero) : cSageMenu("ShopMenu"), hero_(hero) {}
    void OnOpen() override;                     // 0x0014a3f0
    void OnCommand(int id) override;            // 0x0014b560
    void OnSelect(int id, int index) override;  // 0x0014b948

    const std::vector<ShopRow>& Rows() const { return rows_; }
    bool buying() const { return buying_; }  // +0xdc
    int First() const { return first_; }  // prima riga mostrata
    int hero() const { return hero_; }

private:
    void Stock();    // 0x0014c170
    void Refresh();

    int hero_, first_ = 0;
    bool buying_ = true;
    std::vector<ShopRow> rows_;
};

}  // namespace wargstone
