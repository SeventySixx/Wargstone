#include "cSelectMenu.hpp"

#include <algorithm>

#include "../ForgePuzzle.hpp"
#include "../HeroProgress.hpp"
#include "cMessageMenu.hpp"

namespace wargstone {

void cSelectMenu::OnOpen() {
    rows_ = Fill();
    first_ = 0;
    // [Letta] col pad la prima riga è già scelta.
    selected_ = -1;
    Show("butt_okay", false);
    Show("butt_cancel", false);
    Show("butt_help", false);
    if (!rows_.empty()) Pick(0);
    Refresh();
    if (!rows_.empty()) SetFocus("butt_list0");
}

void cSelectMenu::Pick(int row) { selected_ = row; }

void cSelectMenu::Refresh() {
    first_ = std::clamp(first_, 0, std::max(0, static_cast<int>(rows_.size()) - visible_));
    Show("sbar_list", static_cast<int>(rows_.size()) > visible_);
    for (int i = 0; i < visible_; ++i) {
        const std::string button = "butt_list" + std::to_string(i);
        const std::size_t row = static_cast<std::size_t>(first_ + i);
        Show(button, row < rows_.size());
        if (row < rows_.size()) SetText(button, rows_[row].label);
    }
    Show("gp_okay", Ready());
}

void cSelectMenu::OnSelect(int id, int index) {
    if (id != 50) return;
    first_ = index;
    Refresh();
}

void cSelectMenu::OnCommand(int id) {
    if (id == 0) {
        Close();
    } else if (id == 1 && Ready()) {
        Confirm();
    } else if (id >= 10 && id < 10 + visible_) {
        const int row = first_ + id - 10;
        if (row >= static_cast<int>(rows_.size())) return;
        Pick(row);
        Refresh();
    }
}

void cSelectSpellMenu::OnOpen() {
    cSelectMenu::OnOpen();
    if (rows_.empty()) {  // [Letta]: niente da imparare
        cMenuStack& stack = Stack();
        Close();
        stack.Open(std::make_unique<cMessageMenu>("[RESEARCHSPELLS]", "[LEARNTALLSPELLS]"));
    }
}

std::vector<cSelectMenu::Row> cSelectSpellMenu::Fill() {
    std::vector<MonsterData> prisoners;
    for (const SaveEntry& captured : Hero().captured) {
        if (!Game().monsters) break;
        for (const MonsterData& monster : *Game().monsters) {
            if (monster.code == captured.code) prisoners.push_back(monster);
        }
    }
    std::vector<Row> rows;
    for (const std::string& code : Hero().Studiable(prisoners)) {
        const Spell* spell = Game().spells ? Game().spells->Find(code) : nullptr;
        const int score = spell ? spell->score : 0;
        // [Ipotesi] le soglie 250, 500 e 800 si applicano al punteggio di studio dell'incantesimo.
        const int difficulty = score < 250 ? 0 : score < 500 ? 1 : score < 800 ? 2 : 3;
        // Il testo della difficoltà contiene il nome: "%s (moderata)".
        const std::string name = Game().Text("[SPELL_" + code + "_NAME]");
        std::string label = Game().Text("[SPELLDIFF" + std::to_string(difficulty) + "]");
        const std::size_t at = label.find("%s");
        if (at != std::string::npos) label.replace(at, 2, name);
        else label = name + " - " + label;
        rows.push_back({code, label, difficulty});
    }
    return rows;
}

void cSelectSpellMenu::Confirm() {
    cMenuStack& stack = Stack();
    const MenuRequest request{MenuRequest::Kind::StudySpell, hero_,
                              rows_[static_cast<std::size_t>(selected_)].code};
    Close();
    stack.Close("CityMenu");
    stack.Ask(request);
}

std::vector<cSelectMenu::Row> cSelectMountMenu::Fill() {
    std::vector<Row> rows;
    for (const SaveEntry& mount : Hero().mounts) {
        const int level = static_cast<int>(mount.value & 0xffff);
        rows.push_back({mount.code, Game().Text("[MONSTER_" + mount.code + "_NAME]") + " " +
                                        Format("[LEVELN]", level),
                        level});
    }
    return rows;
}

void cSelectMountMenu::Confirm() {
    cMenuStack& stack = Stack();
    const Row row = rows_[static_cast<std::size_t>(selected_)];
    if (row.value >= kMountMaxLevel) {
        stack.Open(std::make_unique<cMessageMenu>("[MOUNTMAXLEVEL0]", "[MOUNTMAXLEVEL1]"));
        return;
    }
    const int chosen = hero_;
    Close();
    stack.Close("CityMenu");
    // [Letta] un avviso con i secondi per turno, poi la battaglia.
    stack.Open(std::make_unique<cMessageMenu>("[TRAINMOUNTS]", "[TRAINMOUNTS_DETAIL]", [&stack, chosen, row] {
        stack.Ask({MenuRequest::Kind::TrainMount, chosen, row.code});
    }));
    if (cSageMenu* message = stack.Top()) {
        if (Widget* text = message->Layout().Find("str_message")) {
            const std::size_t at = text->text.find("%d");
            if (at != std::string::npos) text->text.replace(at, 2, std::to_string(TrainingTurnSeconds(row.value)));
        }
    }
}

std::vector<cSelectMenu::Row> cSelectRuneMenu::Fill() {
    std::vector<Row> rows;
    chosen_ = {-1, -1, -1};
    recipe_.reset();
    if (!Game().runes) return rows;
    for (int kind = 0; kind < 3; ++kind) {
        for (const std::string& rune : Hero().runes) {
            if (Game().runes->KindOf(rune) != kind) continue;
            rows.push_back({rune, Game().Text("[RUNE_" + rune + "_NAME]"), kind});
        }
    }
    return rows;
}

// [Letta] ogni scelta vale per il suo tipo; la prima volta si prende la prima runa di ciascuno.
void cSelectRuneMenu::Pick(int row) {
    if (selected_ < 0) {
        for (int i = 0; i < static_cast<int>(rows_.size()); ++i) {
            int& slot = chosen_[static_cast<std::size_t>(rows_[static_cast<std::size_t>(i)].value)];
            if (slot < 0) slot = i;
        }
    }
    selected_ = row;
    chosen_[static_cast<std::size_t>(rows_[static_cast<std::size_t>(row)].value)] = row;
    recipe_.reset();
    if (chosen_[0] >= 0 && chosen_[1] >= 0 && chosen_[2] >= 0) {
        const auto code = [&](int kind) { return rows_[static_cast<std::size_t>(chosen_[static_cast<std::size_t>(kind)])].code; };
        recipe_ = Game().runes->Craft(code(0), code(1), code(2));
    }
    SetText("str_target", recipe_ ? Game().Text("[FORGEITEMS_TARGET" +
                                                std::to_string(ForgeDifficultyLabel(recipe_->difficulty)) + "]")
                                  : "");
}

void cSelectRuneMenu::Confirm() {
    cMenuStack& stack = Stack();
    for (const SaveEntry& item : Hero().inventory) {
        if (item.code == recipe_->item) {
            stack.Open(std::make_unique<cMessageMenu>("[RUNEDUP_HEADING]", "[RUNEDUP_TEXT]"));
            return;
        }
    }
    const MenuRequest request{MenuRequest::Kind::ForgeItem, hero_, recipe_->item};
    Close();
    stack.Close("CityMenu");
    stack.Ask(request);
}

}  // namespace wargstone
