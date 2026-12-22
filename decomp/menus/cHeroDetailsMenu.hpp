// The hero's inventory (cHeroDetailsMenu, RTTI): nine tabs with a list in cells.
#pragma once

#include <string>
#include <vector>

#include "cSageMenu.hpp"

namespace wargstone {

enum class HeroTab { Items, Spells, Companions, Pets, Mounts, Kingdom, Rumors, Battles, Awards };

class cHeroDetailsMenu : public cSageMenu {
public:
    void Retext(const TextLibrary&) override { Fill(); }  // port
    static constexpr int kRows = 14;
    struct Row {
        bool heading = false;
        std::string code, label;
        bool checked = false, enabled = true;
        int location = -1;  // items: position 0..3, 4 rune
        std::string value;               // second column
        std::vector<std::string> marks;  // symbols after the value (graphics of Assets.xml)
        std::string tail;                // text after the symbols
    };

    explicit cHeroDetailsMenu(int hero) : cSageMenu("HeroDetailsMenu"), hero_(hero) {}
    void OnOpen() override;                     // 0x00120310
    void OnCommand(int id) override;            // 0x001207c8
    void OnSelect(int id, int index) override;  // 50: scrollbar
    void OnFocusBack() override { Fill(); }

    HeroTab Tab() const { return tab_; }
    void SelectTab(HeroTab tab);  // port: a tab clicked with the mouse (L1/R1 on the pad)
    int hero() const { return hero_; }
    const std::vector<Row>& Rows() const { return rows_; }
    int First() const { return first_; }  // first row shown

private:
    SaveHero& Hero() { return Game().heroes.at(static_cast<std::size_t>(hero_)); }
    void Fill();     // 0x00122760
    void Refresh();
    void FocusFirstRow();  // 0x0012b5f0
    void Toggle(Row& row);

    int hero_, first_ = 0;
    HeroTab tab_ = HeroTab::Items;
    std::vector<Row> rows_;
};

}  // namespace wargstone
