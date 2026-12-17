// Le tre scelte della Cittadella: incantesimo da studiare (cSelectSpellMenu), cavalcatura da addestrare
// (cSelectMountMenu) e rune per la forgia (cSelectRuneMenu); nomi originali, RTTI. La base comune è nostra.
#pragma once

#include <array>
#include <string>
#include <vector>

#include "cSageMenu.hpp"

namespace wargstone {

// Elenco a scorrimento: pulsanti `butt_list0..` (id da 10) sulle righe visibili, sette o (rune) otto; `0` annulla,
// `1` conferma.
class cSelectMenu : public cSageMenu {
public:
    void Retext(const TextLibrary& before) override;  // porting
    struct Row {
        std::string code, label;
        int value = 0;  // difficoltà (incantesimi), livello (cavalcature), tipo (rune)
        std::string detail;  // seconda colonna
    };

    void OnOpen() override;
    void OnCommand(int id) override;
    void OnSelect(int id, int index) override;  // 50: barra di scorrimento

    const std::vector<Row>& Rows() const { return rows_; }
    int First() const { return first_; }  // prima riga mostrata
    int Selected() const { return selected_; }

protected:
    cSelectMenu(std::string name, int hero, int visible = 7)
        : cSageMenu(std::move(name)), hero_(hero), visible_(visible) {}
    SaveHero& Hero() { return Game().heroes.at(static_cast<std::size_t>(hero_)); }
    virtual std::vector<Row> Fill() = 0;
    virtual void Pick(int row);
    virtual void Preselect() { Pick(0); }  // la scelta all'apertura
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
    void Retext(const TextLibrary& before) override;  // porting
    explicit cSelectRuneMenu(int hero) : cSelectMenu("SelectRuneMenu", hero, 7) {}
    void OnCommand(int id) override;  // 2: «Scegli Runa» (quadrato)

    const std::optional<RuneTable::Recipe>& Recipe() const { return recipe_; }
    bool Chosen(int row) const { return row == chosen_[0] || row == chosen_[1] || row == chosen_[2]; }
    // Le intestazioni dei tre tipi non hanno codice.
    bool Heading(int row) const { return rows_[static_cast<std::size_t>(row)].code.empty(); }

private:
    std::vector<Row> Fill() override;  // base, modifica, potenza in fila
    void Pick(int row) override;
    void Preselect() override;
    bool Ready() const override { return recipe_.has_value(); }
    void Confirm() override;  // 0x00146830

    std::array<int, 3> chosen_{-1, -1, -1};  // +0x6c: riga scelta per tipo
    std::optional<RuneTable::Recipe> recipe_;
};

}  // namespace wargstone
