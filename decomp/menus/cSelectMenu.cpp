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
    if (!rows_.empty()) Preselect();
    Refresh();
    for (std::size_t i = 0; i < rows_.size() && static_cast<int>(i) < visible_; ++i) {
        if (rows_[i].code.empty()) continue;
        SetFocus("butt_list" + std::to_string(i));
        break;
    }
}

void cSelectMenu::Pick(int row) { selected_ = row; }

void cSelectMenu::Refresh() {
    first_ = std::clamp(first_, 0, std::max(0, static_cast<int>(rows_.size()) - visible_));
    Show("sbar_list", true);  // [Verificato in gioco] resta anche quando non scorre
    for (int i = 0; i < visible_; ++i) {
        const std::string button = "butt_list" + std::to_string(i);
        const std::size_t row = static_cast<std::size_t>(first_ + i);
        Show(button, row < rows_.size());
        if (row >= rows_.size()) continue;
        SetText(button, rows_[row].label);
        Enable(button, !rows_[row].code.empty());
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
    // [Verificato in gioco] una riga per ogni prigioniero che insegna l'incantesimo, anche ripetuto; a destra il
    // nome del prigioniero con la difficoltà.
    std::vector<Row> rows;
    for (const MonsterData& monster : prisoners) {
        for (const std::string& code : monster.teaches) {
            const auto& known = Hero().class_spells;
            if (std::any_of(known.begin(), known.end(), [&](const ClassSpell& spell) { return spell.code == code; })) {
                continue;
            }
            const Spell* spell = Game().spells ? Game().spells->Find(code) : nullptr;
            // [Letta] 0x001482c0: punteggio meno 5 per ogni maschera e chiave, soglie 250, 500 e 800.
            const int score = spell ? spell->score - 5 * (spell->masks + spell->keys) : 0;
            const int difficulty = score < 250 ? 0 : score < 500 ? 1 : score < 800 ? 2 : 3;
            // Il testo della difficoltà contiene il nome: "%s (moderata)".
            const std::string name = Game().Text("[MONSTER_" + monster.code + "_NAME]");
            std::string detail = Game().Text("[SPELLDIFF" + std::to_string(difficulty) + "]");
            const std::size_t at = detail.find("%s");
            if (at != std::string::npos) detail.replace(at, 2, name);
            else detail = name + " - " + detail;
            rows.push_back({code, Game().Text("[SPELL_" + code + "_NAME]"), difficulty, detail});
        }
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
        rows.push_back({mount.code, Game().Text("[MONSTER_" + mount.code + "_NAME]"), level,
                        Format("[LEVELN]", level)});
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
    // [Verificato in gioco] il livello dell'avversario e i secondi per turno, «No» (Cittadella) o «Sì» (battaglia).
    int base = 1;
    if (Game().monsters) {
        for (const MonsterData& monster : *Game().monsters) {
            if (monster.code == row.code) base = monster.base_level;
        }
    }
    const int level = TrainingOpponentLevel(base, row.value);
    stack.Open(std::make_unique<cYesNoMenu>("[TRAINMOUNTS]", "[TRAINMOUNTS_DETAIL]", [&stack, chosen, row](bool yes) {
        if (!yes) return;
        stack.Close("CityMenu");
        stack.Ask({MenuRequest::Kind::TrainMount, chosen, row.code});
    }));
    cSageMenu* question = stack.Top();
    Close();  // sotto la domanda: la città non riprende il fuoco e tiene la sua riga ([Verificato in gioco])
    if (cSageMenu* message = question = stack.Top()) {
        if (Widget* text = message->Layout().Find("str_message")) {
            for (const int value : {level, TrainingTurnSeconds(row.value)}) {
                const std::size_t at = text->text.find("%d");
                if (at != std::string::npos) text->text.replace(at, 2, std::to_string(value));
            }
        }
    }
}

std::vector<cSelectMenu::Row> cSelectRuneMenu::Fill() {
    std::vector<Row> rows;
    chosen_ = {-1, -1, -1};
    recipe_.reset();
    if (!Game().runes) return rows;
    static const char* const kHeadings[3] = {"[BASERUNE_HDR]", "[MODIFIERRUNE_HDR]", "[POWERRUNE_HDR]"};
    for (int kind = 0; kind < 3; ++kind) {
        rows.push_back({"", Game().Text(kHeadings[kind]), kind});
        for (const std::string& rune : Hero().runes) {
            if (Game().runes->KindOf(rune) != kind) continue;
            rows.push_back({rune, Game().Text("[RUNE_" + rune + "_NAME]"), kind});
        }
    }
    return rows;
}

// [Verificato in gioco] all'apertura non è scelta nessuna runa; la difficoltà mostrata è la più bassa.
void cSelectRuneMenu::Preselect() { SetText("str_target", Game().Text("[FORGEITEMS_TARGET0]")); }

void cSelectRuneMenu::OnCommand(int id) {
    if (id != 2) {
        cSelectMenu::OnCommand(id);
        return;
    }
    if (Focus().rfind("butt_list", 0) != 0) return;
    const int row = first_ + std::stoi(Focus().substr(9));
    if (row >= static_cast<int>(rows_.size())) return;
    Pick(row);
    Refresh();
}

// [Letta] ogni scelta vale per il suo tipo.
void cSelectRuneMenu::Pick(int row) {
    if (rows_[static_cast<std::size_t>(row)].code.empty()) return;
    selected_ = row;
    chosen_[static_cast<std::size_t>(rows_[static_cast<std::size_t>(row)].value)] = row;
    recipe_.reset();
    if (chosen_[0] >= 0 && chosen_[1] >= 0 && chosen_[2] >= 0) {
        const auto code = [&](int kind) { return rows_[static_cast<std::size_t>(chosen_[static_cast<std::size_t>(kind)])].code; };
        recipe_ = Game().runes->Craft(code(0), code(1), code(2));
    }
    SetText("str_target", recipe_ ? Game().Text("[FORGEITEMS_TARGET" +
                                                std::to_string(ForgeDifficultyLabel(recipe_->difficulty)) + "]")
                                  : Game().Text("[FORGEITEMS_TARGET0]"));
}

void cSelectRuneMenu::Confirm() {
    cMenuStack& stack = Stack();
    const MenuRequest request{MenuRequest::Kind::ForgeItem, hero_, recipe_->item};
    for (const SaveEntry& item : Hero().inventory) {
        if (item.code != recipe_->item) continue;
        // [Letto] 0x00146830: l'oggetto c'è già; con «Sì» si gioca lo stesso, senza avere un secondo oggetto.
        stack.Open(std::make_unique<cYesNoMenu>("[RUNEDUP_HEADING]", "[RUNEDUP_TEXT]",
                                                [this, &stack, request](bool yes) {
            if (!yes) return;
            Close();
            stack.Close("CityMenu");
            stack.Ask(request);
        }));
        return;
    }
    Close();
    stack.Close("CityMenu");
    stack.Ask(request);
}

}  // namespace wargstone
