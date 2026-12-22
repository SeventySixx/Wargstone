#include "cHeroDetailsMenu.hpp"

#include <algorithm>

#include "cCompanionMenu.hpp"

namespace wargstone {

namespace {

constexpr int kTabs = 9;
const char* const kTitles[kTabs] = {"MAGICITEMS", "SPECIALABILITIES", "COMPANIONS", "PETS",  "MOUNTS",
                                    "KINGDOM",    "RUMORS",           "VICTORIES",  "AWARDS"};

std::string Named(const char* kind, const std::string& code) { return std::string("[") + kind + "_" + code + "_NAME]"; }

}  // namespace

void cHeroDetailsMenu::OnOpen() {
    tab_ = static_cast<HeroTab>(Game().hero_tab);
    Show("butt_close", false);
    Show("butt_help", false);
    Fill();
    FocusFirstRow();
}

void cHeroDetailsMenu::Fill() {
    const SaveHero& hero = Hero();
    const int tab = static_cast<int>(tab_);
    SetText("str_title", Game().Text(std::string("[") + kTitles[tab] + "]"));
    SetText("str_help", Game().Text(std::string("[") + kTitles[tab] + "_HELP]"));
    // How many spells or companions are chosen.
    int chosen = 0;
    for (const ClassSpell& spell : hero.class_spells) chosen += tab_ == HeroTab::Spells && spell.equipped;
    for (const SaveEntry& companion : hero.companions) {
        chosen += tab_ == HeroTab::Companions && CompanionSelected(hero, companion.code);
    }
    SetText("str_details", tab_ == HeroTab::Spells       ? Format("[SPECIALABILITIES_DETAILS]", chosen)
                           : tab_ == HeroTab::Companions ? Format("[COMPANIONS_DETAILS]", chosen)
                                                         : "");
    // [Verified in game] the frame of the chosen tab is 6 points to the left of its icon.
    if (const Widget* icon = Layout().Find("icon_tab" + std::to_string(tab))) {
        const int left = icon->x - 6;
        if (Widget* mark = Layout().Find("icon_tab_hi")) mark->x = left;
    }
    rows_.clear();
    const auto add = [&](const std::string& code, const std::string& key, bool checked = false) {
        rows_.push_back({false, code, Game().Text(key), checked, true});
    };
    // [Verified in memory] the columns and texts of every tab (data of `img_herodetails`, 0x002f9318).
    switch (tab_) {
        case HeroTab::Items:
            // [Verified in memory] four groups by position in the order of the item table (items the table does not
            // know do not appear), then the runes in the order in which they are saved.
            for (int location = 0; location < 4; ++location) {
                std::vector<const SaveEntry*> group;
                for (const SaveEntry& item : hero.inventory) {
                    const ShopItem* data = Game().items ? FindItem(*Game().items, item.code) : nullptr;
                    if (Game().items ? data && data->location == location : location == 0) group.push_back(&item);
                }
                if (group.empty()) continue;
                if (Game().items) {
                    std::sort(group.begin(), group.end(), [this](const SaveEntry* a, const SaveEntry* b) {
                        return FindItem(*Game().items, a->code) < FindItem(*Game().items, b->code);
                    });
                }
                rows_.push_back({true, "", Game().Text("[ITMLOC" + std::to_string(location) + "_HEADING]")});
                for (const SaveEntry* item : group) {
                    const ShopItem* data = Game().items ? FindItem(*Game().items, item->code) : nullptr;
                    add(item->code, Named("ITEM", item->code), item->value == 1);
                    rows_.back().enabled = !data || CanUse(hero, *data);
                    rows_.back().location = location;
                    rows_.back().marks = {"img_ci_locn" + std::to_string(location)};
                    if (item->code[0] == 'J') rows_.back().marks.push_back("img_ci_rune");  // created in the Forge
                }
            }
            if (!hero.runes.empty()) rows_.push_back({true, "", Game().Text("[ITMLOC4_HEADING]")});
            for (const std::string& rune : hero.runes) {
                add(rune, Named("RUNE", rune));
                rows_.back().location = 4;
            }
            break;
        case HeroTab::Spells:
            for (const ClassSpell& spell : hero.class_spells) {
                add(spell.code, Named("SPELL", spell.code), spell.equipped);
                rows_.back().enabled = spell.unlocked;
                rows_.back().value = spell.source == 2 ? Game().Text("[LEARN_RESEARCH]")
                                     : Format(spell.unlocked ? "[LEVELN]" : "[LEVELNREQ]", spell.level);
            }
            break;
        case HeroTab::Companions:
            for (const SaveEntry& companion : hero.companions) {
                const bool chosen_one = CompanionSelected(hero, companion.code);
                add(companion.code, Named("COMP", companion.code), chosen_one);
                if (chosen_one) rows_.back().value = Game().Text("[INPARTY]");
            }
            break;
        case HeroTab::Pets:
            if (hero.captured.empty()) {
                for (const char* key : {"[CAPTURE_LISTHELP0]", "[CAPTURE_LISTHELP1]", "[CAPTURE_LISTHELP2]"}) add("", key);
            }
            for (const SaveEntry& pet : hero.captured) {
                add(pet.code, Named("MONSTER", pet.code));
                if (!Game().monsters) continue;
                for (const MonsterData& monster : *Game().monsters) {
                    if (monster.code != pet.code) continue;
                    // One symbol per taught spell: green if the hero already knows it.
                    for (const std::string& code : monster.teaches) {
                        const bool known = std::any_of(hero.class_spells.begin(), hero.class_spells.end(),
                                                       [&](const ClassSpell& s) { return s.code == code; });
                        rows_.back().marks.push_back(known ? "img_ci_spell1" : "img_ci_spell0");
                    }
                }
            }
            break;
        case HeroTab::Mounts:
            // [Read] 0x00125f80: with an empty list the rows explain how to capture.
            if (hero.mounts.empty()) {
                for (const char* key : {"[CAPTURE_LISTHELP0m]", "[CAPTURE_LISTHELP1m]", "[CAPTURE_LISTHELP2m]"}) add("", key);
            }
            for (std::size_t i = 0; i < hero.mounts.size(); ++i) {
                add(hero.mounts[i].code, Named("MONSTER", hero.mounts[i].code), static_cast<int>(i) == hero.mount);
                rows_.back().value = Format("[LEVELN]", static_cast<int>(hero.mounts[i].value & 0xffff));
            }
            break;
        case HeroTab::Kingdom:
            for (const SaveBytes<12>& place : hero.places) {
                const std::string code(place.begin(), place.begin() + 4);
                if (!place[4] || code[0] != 'C') continue;
                add(code, Named("CITY", code), true);
                // [Read] 0x00128e18: rebelled "Under siege!"; state 1 the capital.
                if (place[5]) {
                    rows_.back().value = Game().Text("[BESIEGED]");
                } else if (place[6] == 1 || code == "CBAR") {
                    rows_.back().value = Game().Text("[HOMECITY]");
                } else if (Game().map && Game().map->places.count(code)) {
                    int income = Game().map->places.at(code).income;
                    if (hero.buildings[7]) income += income / 2;
                    std::string text = Game().Text("[NOFNGOLD]");
                    for (const int number : {place[8] | place[9] << 8, income}) {
                        const std::size_t at = text.find("%d");
                        if (at != std::string::npos) text.replace(at, 2, std::to_string(number));
                    }
                    rows_.back().value = text;
                }
            }
            break;
        case HeroTab::Rumors:
            for (const SaveEntry& rumor : hero.rumors) {
                add(rumor.code, Named("RUMOR", rumor.code), (rumor.value & 0xff) != 0);
            }
            break;
        case HeroTab::Battles:
            for (const SaveEntry& monster : hero.monster_record) {
                add(monster.code, Named("MONSTER", monster.code));
                rows_.back().value = std::to_string(monster.value >> 16) + " / " +
                                     std::to_string(monster.value & 0xffff);
            }
            break;
        case HeroTab::Awards:
            for (const std::string& award : hero.awards) {
                add(award, Named("AWD", award));
                const auto bonus = Game().awards.find(award);
                if (bonus == Game().awards.end() || bonus->second.first < 0) continue;
                static const char* const kStats[7] = {"earth", "fire", "air", "water", "battle", "cunning", "morale"};
                rows_.back().marks = {std::string("img_ci_") + kStats[bonus->second.first]};
                rows_.back().tail = std::to_string(bonus->second.second);
            }
            break;
    }
    // [Verified in game] "More info" only where there is a description to open.
    const bool described = tab_ != HeroTab::Pets && tab_ != HeroTab::Rumors && tab_ != HeroTab::Battles &&
                           tab_ != HeroTab::Awards;
    Show("str_hlp0", described);
    Show("icon_hlp0", described);
    Refresh();
}

// [Verified in game] the choice starts from the first useful row, not from the button stated by the file.
void cHeroDetailsMenu::FocusFirstRow() {
    for (std::size_t i = 0; i < rows_.size() && i < static_cast<std::size_t>(kRows); ++i) {
        if (rows_[i].heading || !rows_[i].enabled) continue;
        SetFocus("chk_" + std::to_string(i));
        return;
    }
}

void cHeroDetailsMenu::Refresh() {
    first_ = std::clamp(first_, 0, std::max(0, static_cast<int>(rows_.size()) - kRows));
    Show("sbar_list", true);  // [Verified in game] stays even with few elements, greyed
    for (int i = 0; i < kRows; ++i) {
        const std::string name = "chk_" + std::to_string(i);
        const std::size_t row = static_cast<std::size_t>(first_ + i);
        Show(name, row < rows_.size() && !rows_[row].heading);
        if (row >= rows_.size() || rows_[row].heading) continue;
        SetText(name, rows_[row].label);
        Enable(name, rows_[row].enabled);
        if (Widget* box = Layout().Find(name)) {
            box->selection = rows_[row].checked ? 1 : 0;
            box->checked = rows_[row].checked;
            // [Verified in game] no box for prisoners, victories and awards; grey mark in the Kingdom, "!" for the
            // important entries.
            const bool bare = tab_ == HeroTab::Pets || tab_ == HeroTab::Battles || tab_ == HeroTab::Awards;
            box->attributes["graphic_off"] = bare ? "img_blank" : "asset_buttoff";
            box->attributes["graphic_on"] = bare                        ? "img_blank"
                                            : tab_ == HeroTab::Rumors   ? "img_buttbang_act"
                                            : tab_ == HeroTab::Kingdom  ? "img_button_gray"
                                                                        : "asset_button";
        }
    }
}

void cHeroDetailsMenu::Toggle(Row& row) {
    SaveHero& hero = Hero();
    if (row.code.empty()) return;  // the explanation rows
    const bool wanted = !row.checked;
    switch (tab_) {
        case HeroTab::Items: {
            if (row.location == 4) return;  // the runes can only be looked at
            // [Read] 0x0018bbb0: wearing one removes the one in the same position.
            const ShopItem* chosen = Game().items ? FindItem(*Game().items, row.code) : nullptr;
            for (SaveEntry& item : hero.inventory) {
                const ShopItem* data = Game().items ? FindItem(*Game().items, item.code) : nullptr;
                if (item.code == row.code) item.value = wanted ? 1 : 0;
                else if (wanted && chosen && data && data->location == chosen->location) item.value = 0;
            }
            break;
        }
        case HeroTab::Spells: {
            const auto equipped = std::count_if(hero.class_spells.begin(), hero.class_spells.end(),
                                                [](const ClassSpell& spell) { return spell.equipped; });
            if (wanted && equipped >= kSpellSlots) return;
            for (ClassSpell& spell : hero.class_spells) {
                if (spell.code == row.code) spell.equipped = wanted;
            }
            break;
        }
        case HeroTab::Mounts: {
            int index = 0;
            for (const SaveEntry& mount : hero.mounts) {
                if (mount.code == row.code) break;
                ++index;
            }
            hero.mount = wanted ? index : -1;
            break;
        }
        case HeroTab::Rumors:
            for (SaveEntry& rumor : hero.rumors) {
                if (rumor.code == row.code) rumor.value = wanted ? 1 : 0;
            }
            break;
        case HeroTab::Companions:
            if (!Game().companions) return;
            for (const CompanionData& companion : *Game().companions) {
                if (companion.code == row.code) {
                    Stack().Open(std::make_unique<cCompanionMenu>(hero_, companion));
                }
            }
            return;  // the companion's page decides
        default: return;  // animals, kingdom, victories and awards can only be looked at
    }
    Stack().Ask({MenuRequest::Kind::SaveHeroes, hero_});
    Fill();
}

void cHeroDetailsMenu::OnSelect(int id, int index) {
    if (id != 50) return;
    first_ = index;
    Refresh();
}

void cHeroDetailsMenu::SelectTab(HeroTab tab) {
    tab_ = tab;
    Game().hero_tab = static_cast<int>(tab_);
    first_ = 0;
    Fill();
    FocusFirstRow();
}

void cHeroDetailsMenu::OnCommand(int id) {
    if (id == 0) {
        Close();
    } else if (id == 30 || id == 31) {
        SelectTab(static_cast<HeroTab>((static_cast<int>(tab_) + (id == 30 ? kTabs - 1 : 1)) % kTabs));
    } else if (id >= 10 && id < 10 + kRows) {
        const std::size_t row = static_cast<std::size_t>(first_ + id - 10);
        if (row < rows_.size() && !rows_[row].heading && rows_[row].enabled) Toggle(rows_[row]);
    }
}

}  // namespace wargstone
