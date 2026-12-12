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
    tab_ = HeroTab::Items;
    Show("butt_close", false);
    Show("butt_help", false);
    Fill();
}

void cHeroDetailsMenu::Fill() {
    const SaveHero& hero = Hero();
    const int tab = static_cast<int>(tab_);
    SetText("str_title", Game().Text(std::string("[") + kTitles[tab] + "]"));
    SetText("str_help", Game().Text(std::string("[") + kTitles[tab] + "_HELP]"));
    // Quanti incantesimi o compagni sono scelti.
    int chosen = 0;
    for (const ClassSpell& spell : hero.class_spells) chosen += tab_ == HeroTab::Spells && spell.equipped;
    for (const SaveEntry& companion : hero.companions) {
        chosen += tab_ == HeroTab::Companions && CompanionSelected(hero, companion.code);
    }
    SetText("str_details", tab_ == HeroTab::Spells       ? Format("[SPECIALABILITIES_DETAILS]", chosen)
                           : tab_ == HeroTab::Companions ? Format("[COMPANIONS_DETAILS]", chosen)
                                                         : "");
    rows_.clear();
    const auto add = [&](const std::string& code, const std::string& key, bool checked = false) {
        rows_.push_back({false, code, Game().Text(key), checked, true});
    };
    switch (tab_) {
        case HeroTab::Items:
            // [Letta] quattro gruppi per posizione, con la loro intestazione.
            for (int location = 0; location < 4; ++location) {
                bool headed = false;
                for (const SaveEntry& item : hero.inventory) {
                    const ShopItem* data = Game().items ? FindItem(*Game().items, item.code) : nullptr;
                    if ((data ? data->location : 0) != location) continue;
                    if (!headed) {
                        headed = true;
                        rows_.push_back({true, "", Game().Text("[ITMLOC" + std::to_string(location) + "_HEADING]")});
                    }
                    add(item.code, Named("ITEM", item.code), item.value == 1);
                    rows_.back().enabled = !data || CanUse(hero, *data);
                }
            }
            break;
        case HeroTab::Spells:
            for (const ClassSpell& spell : hero.class_spells) {
                if (spell.unlocked) add(spell.code, Named("SPELL", spell.code), spell.equipped);
            }
            break;
        case HeroTab::Companions:
            for (const SaveEntry& companion : hero.companions) {
                add(companion.code, Named("COMP", companion.code), CompanionSelected(hero, companion.code));
            }
            break;
        case HeroTab::Pets:
            for (const SaveEntry& pet : hero.captured) add(pet.code, Named("MONSTER", pet.code));
            break;
        case HeroTab::Mounts:
            for (std::size_t i = 0; i < hero.mounts.size(); ++i) {
                add(hero.mounts[i].code, Named("MONSTER", hero.mounts[i].code), static_cast<int>(i) == hero.mount);
                rows_.back().label += " " + Format("[LEVELN]", static_cast<int>(hero.mounts[i].value & 0xffff));
            }
            break;
        case HeroTab::Kingdom:
            for (const SaveBytes<12>& place : hero.places) {
                const std::string code(place.begin(), place.begin() + 4);
                if (place[4] && code[0] == 'C') add(code, Named("CITY", code));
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
                rows_.back().label += " " + std::to_string(monster.value >> 16) + "/" +
                                      std::to_string(monster.value & 0xffff);
            }
            break;
        case HeroTab::Awards:
            for (const std::string& award : hero.awards) add(award, Named("AWARD", award));
            break;
    }
    Refresh();
}

void cHeroDetailsMenu::Refresh() {
    first_ = std::clamp(first_, 0, std::max(0, static_cast<int>(rows_.size()) - kRows));
    Show("sbar_list", static_cast<int>(rows_.size()) > kRows);
    for (int i = 0; i < kRows; ++i) {
        const std::string name = "chk_" + std::to_string(i);
        const std::size_t row = static_cast<std::size_t>(first_ + i);
        Show(name, row < rows_.size());
        if (row >= rows_.size()) continue;
        SetText(name, rows_[row].label);
        Enable(name, !rows_[row].heading && rows_[row].enabled);
        if (Widget* box = Layout().Find(name)) {
            box->selection = rows_[row].checked ? 1 : 0;
            box->checked = rows_[row].checked;
        }
    }
}

void cHeroDetailsMenu::Toggle(Row& row) {
    SaveHero& hero = Hero();
    const bool wanted = !row.checked;
    switch (tab_) {
        case HeroTab::Items: {
            // [Letta] 0x0018bbb0: indossarne uno toglie quello nella stessa posizione.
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
            return;  // la scheda del compagno decide
        default: return;  // animali, regno, vittorie e premi si guardano soltanto
    }
    Stack().Ask({MenuRequest::Kind::SaveHeroes, hero_});
    Fill();
}

void cHeroDetailsMenu::OnSelect(int id, int index) {
    if (id != 50) return;
    first_ = index;
    Refresh();
}

void cHeroDetailsMenu::OnCommand(int id) {
    if (id == 0) {
        Close();
    } else if (id == 30 || id == 31) {
        tab_ = static_cast<HeroTab>((static_cast<int>(tab_) + (id == 30 ? kTabs - 1 : 1)) % kTabs);
        first_ = 0;
        Fill();
    } else if (id >= 10 && id < 10 + kRows) {
        const std::size_t row = static_cast<std::size_t>(first_ + id - 10);
        if (row < rows_.size() && !rows_[row].heading && rows_[row].enabled) Toggle(rows_[row]);
    }
}

}  // namespace wargstone
