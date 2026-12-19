#include "cTavernMenu.hpp"

#include <algorithm>

#include "cMessageMenu.hpp"

namespace wargstone {

namespace {

int Scrolled(int first, std::size_t count, int rows) {
    return std::clamp(first, 0, std::max(0, static_cast<int>(count) - rows));
}

}  // namespace

void cTavernMenu::OnOpen() {
    Show("butt_done", false);
    Show("butt_help", false);
    Refresh();
    if (!rows_.empty()) SetFocus("butt_buy0");  // [Verified in game] the choice starts from the first entry
}

void cTavernMenu::Refresh() {
    const SaveHero& hero = Game().heroes.at(static_cast<std::size_t>(hero_));
    rows_.clear();
    if (Game().rumors && Game().map) rows_ = RumorsAt(hero, *Game().rumors, *Game().map, place_);
    std::stable_sort(rows_.begin(), rows_.end(), [](const Rumor* a, const Rumor* b) { return a->cost < b->cost; });
    first_ = Scrolled(first_, rows_.size(), kRows);
    SetText("str_gold", Format("[YOUHAVEGOLD]", hero.gold));
    SetText("str_norumors", Game().Text("[NORUMORS]"));
    Show("str_norumors", rows_.empty());
    Show("sbar_list", true);  // [Verified in game] present even with few entries
    for (int i = 0; i < kRows; ++i) {
        const std::string button = "butt_buy" + std::to_string(i);
        const std::size_t row = static_cast<std::size_t>(first_ + i);
        Show(button, row < rows_.size());
        if (row >= rows_.size()) continue;
        SetText(button, Game().Text("[RUMOR_" + rows_[row]->code + "_NAME]"));
        Enable(button, hero.gold >= rows_[row]->cost);
    }
}

void cTavernMenu::OnSelect(int id, int index) {
    if (id != 50) return;
    first_ = index;
    Refresh();
}

void cTavernMenu::OnCommand(int id) {
    if (id == 0) {
        Close();
        return;
    }
    const std::size_t row = static_cast<std::size_t>(first_ + id - 10);
    if (id < 10 || id >= 10 + kRows || row >= rows_.size()) return;
    const Rumor& rumor = *rows_[row];
    if (!HearRumor(Game().heroes.at(static_cast<std::size_t>(hero_)), rumor)) return;
    Stack().Sound("snd_buy");  // [Read] cTavernMenu::vf11
    Stack().Ask({MenuRequest::Kind::SaveHeroes, hero_});
    const std::string code = rumor.code;
    Refresh();
    if (!rows_.empty()) SetFocus("butt_buy0");  // [Read] 0x00158ac0
    Stack().Open(std::make_unique<cMessageMenu>("[RUMOR_" + code + "_NAME]", "[RUMOR_" + code + "_DESC]",
                                                std::function<void()>{}, "QuestMessageMenu"));
}

void cShopMenu::OnOpen() {
    // [Verified] with the pad the keys are used, not the on-screen buttons.
    for (const char* button : {"butt_done", "butt_mode", "butt_help"}) Show(button, false);
    buying_ = true;
    Stock();
    // [Verified in game] the choice starts from the first entry on sale.
    for (std::size_t i = 0; i < rows_.size() && i < static_cast<std::size_t>(kRows); ++i) {
        if (rows_[i].heading) continue;
        SetFocus("butt_buy" + std::to_string(i));
        break;
    }
}

void cShopMenu::Stock() {
    const SaveHero& hero = Game().heroes.at(static_cast<std::size_t>(hero_));
    rows_.clear();
    if (Game().items) rows_ = buying_ ? ShopStock(hero, *Game().items) : ShopSales(hero, *Game().items);
    first_ = 0;
    Refresh();
}

void cShopMenu::Refresh() {
    const SaveHero& hero = Game().heroes.at(static_cast<std::size_t>(hero_));
    first_ = Scrolled(first_, rows_.size(), kRows);
    SetText("str_title", Game().Text(buying_ ? "[BUYITEMS]" : "[SELLITEMS]"));
    SetText("gp_mode", Game().Text(buying_ ? "[SELLITEMS_]" : "[BUYITEMS_]"));
    SetText("gp_action", Game().Text(buying_ ? "[BUYSELECTED]" : "[SELLSELECTED]"));
    SetText("str_gold", Format("[YOUHAVEGOLD]", hero.gold));
    SetText("str_noitems", Game().Text(buying_ ? "[NOITEMS_BUY]" : "[NOITEMS_SELL]"));
    Show("str_noitems", rows_.empty());
    Show("sbar_list", static_cast<int>(rows_.size()) > kRows);
    for (int i = 0; i < kRows; ++i) {
        const std::string button = "butt_buy" + std::to_string(i);
        const std::size_t row = static_cast<std::size_t>(first_ + i);
        // The headers have no button.
        Show(button, row < rows_.size() && !rows_[row].heading);
        if (row >= rows_.size() || rows_[row].heading) continue;
        const ShopRow& entry = rows_[row];
        SetText(button, Game().Text("[ITEM_" + entry.code + "_NAME]"));
        // [Read] you buy if the gold is enough and the hero can use it; you can always sell.
        Enable(button, !buying_ || (entry.allowed && hero.gold >= entry.price));
    }
}

void cShopMenu::OnSelect(int id, int index) {
    if (id != 50) return;
    first_ = index;
    Refresh();
}

void cShopMenu::OnCommand(int id) {
    // The writing "Buy item" / "Sell item" (`gp_action`, ✕) applies to the chosen row.
    if (id == 30 && Focus().rfind("butt_buy", 0) == 0) id = 10 + std::stoi(Focus().substr(8));
    if (id == 0) {
        Close();
    } else if (id == 1) {
        buying_ = !buying_;
        Stock();
    } else if (id >= 10 && id < 10 + kRows) {
        const std::size_t row = static_cast<std::size_t>(first_ + id - 10);
        if (row >= rows_.size() || rows_[row].heading) return;
        const ShopRow chosen = rows_[row];
        // [Read] 0x0014b560 (0x0014b6c4, 0x0014b6d0): without gold or without the requirement not even confirmation is
        // asked.
        const int gold = Game().heroes.at(static_cast<std::size_t>(hero_)).gold;
        if (buying_ && (!chosen.allowed || gold < chosen.price)) return;
        Stack().Open(std::make_unique<cYesNoMenu>(
            "[SHOP]", buying_ ? "[CONFIRM_BUY]" : "[CONFIRM_SELL]", [this, chosen](bool yes) {
                if (!yes) return;
                SaveHero& hero = Game().heroes.at(static_cast<std::size_t>(hero_));
                const bool done = buying_ ? Buy(hero, chosen, *Game().items) : Sell(hero, chosen);
                if (!done) return;
                Stack().Sound("snd_buy");  // [Read] 0x0014bb80, 0x0014be30
                Stack().Ask({MenuRequest::Kind::SaveHeroes, hero_});
                const int first = first_;
                Stock();
                first_ = first;
                Refresh();
                // [Verified in game] an item bought and not worn can be worn at once (0x0014bb80).
                if (buying_ && FindItem(*Game().items, chosen.code) && !Wearing(hero, chosen.code)) {
                    Stack().Open(std::make_unique<cYesNoMenu>(
                        "[OFFERTOEQUIP0]", "[OFFERTOEQUIP1]", [this, code = chosen.code](bool equip) {
                            if (!equip) return;
                            EquipItem(Game().heroes.at(static_cast<std::size_t>(hero_)), code, *Game().items);
                            Stack().Ask({MenuRequest::Kind::SaveHeroes, hero_});
                        }));
                }
            }));
    }
}

}  // namespace wargstone
