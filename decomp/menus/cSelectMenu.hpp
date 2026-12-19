// The three choices of the Citadel: spell to study (cSelectSpellMenu), mount to train (cSelectMountMenu) and runes for
// the forge (cSelectRuneMenu); original names, RTTI. The common base is ours.
#pragma once

#include <array>
#include <string>
#include <vector>

#include "cSageMenu.hpp"

namespace wargstone {

// Scrolling list: `butt_list0..` buttons (id from 10) on the visible rows, seven or (runes) eight; `0` cancel, `1`
// confirm.
class cSelectMenu : public cSageMenu {
public:
    void Retext(const TextLibrary& before) override;  // port
    struct Row {
        std::string code, label;
        int value = 0;  // difficulty (spells), level (mounts), type (runes)
        std::string detail;  // second column
    };

    void OnOpen() override;
    void OnCommand(int id) override;
    void OnSelect(int id, int index) override;  // 50: scrollbar

    const std::vector<Row>& Rows() const { return rows_; }
    int First() const { return first_; }  // first row shown
    int Visible() const { return visible_; }
    int Selected() const { return selected_; }

protected:
    cSelectMenu(std::string name, int hero, int visible = 7)
        : cSageMenu(std::move(name)), hero_(hero), visible_(visible) {}
    SaveHero& Hero() { return Game().heroes.at(static_cast<std::size_t>(hero_)); }
    virtual std::vector<Row> Fill() = 0;
    virtual void Pick(int row);
    virtual void Preselect() { Pick(0); }  // the choice on opening
    virtual bool Ready() const { return selected_ >= 0; }
    virtual void Confirm() = 0;
    void Refresh();

    int hero_, visible_, first_ = 0, selected_ = -1;
    std::vector<Row> rows_;
};

class cSelectSpellMenu : public cSelectMenu {
public:
    explicit cSelectSpellMenu(int hero) : cSelectMenu("SelectSpellMenu", hero) {}
    void OnOpen() override;  // 0x001482c0

private:
    std::vector<Row> Fill() override;
    void Confirm() override;  // 0x00148e30
};

class cSelectMountMenu : public cSelectMenu {
public:
    explicit cSelectMountMenu(int hero) : cSelectMenu("SelectMountMenu", hero) {}

private:
    std::vector<Row> Fill() override;
    void Confirm() override;  // 0x00142d90
};

class cSelectRuneMenu : public cSelectMenu {
public:
    void Retext(const TextLibrary& before) override;  // port
    explicit cSelectRuneMenu(int hero) : cSelectMenu("SelectRuneMenu", hero, 7) {}
    void OnCommand(int id) override;  // 2: "Choose Rune" (square)

    const std::optional<RuneTable::Recipe>& Recipe() const { return recipe_; }
    bool Chosen(int row) const { return row == chosen_[0] || row == chosen_[1] || row == chosen_[2]; }
    // The headers of the three types have no code.
    bool Heading(int row) const { return rows_[static_cast<std::size_t>(row)].code.empty(); }

private:
    std::vector<Row> Fill() override;  // base, modifier, power in a row
    void Pick(int row) override;
    void Preselect() override;
    bool Ready() const override { return recipe_.has_value(); }
    void Confirm() override;  // 0x00146830

    std::array<int, 3> chosen_{-1, -1, -1};  // +0x6c: chosen row per type
    std::optional<RuneTable::Recipe> recipe_;
};

}  // namespace wargstone
