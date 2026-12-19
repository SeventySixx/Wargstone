#include "cMapMenu.hpp"

#include <algorithm>

#include "cCityMenu.hpp"
#include "cGetQuestMenu.hpp"
#include "cHeroDetailsMenu.hpp"
#include "cLevelUpMenu.hpp"
#include "cPauseMenu.hpp"
#include "cTavernMenu.hpp"

namespace wargstone {

namespace {

// [Read] the places `C...` are cities, `W...` points, `R...` ruins.
std::string PlaceKey(const std::string& code, const char* field) {
    const char* kind = code.empty() || code[0] == 'C' ? "CITY" : code[0] == 'W' ? "WAYPOINT" : "RUIN";
    return std::string("[") + kind + "_" + code + "_" + field + "]";
}

}  // namespace

void cMapMenu::OnOpen() {
    pointed_ = Hero().location;
    // In the map file the "+" (310, 54) is above the circle icon and far from the glow (485, 38). By user's choice
    // (2026-12-16) it is put in the glow, with the offset of the single player menu ([Verified in game]: +15, +17).
    if (const Widget* glow = Layout().Find("icon_levelup")) {
        if (Widget* plus = Layout().Find("butt_levelup")) {
            plus->x = glow->x + 15;
            plus->y = glow->y + 17;
        }
    }
    Show("butt_levelup", false);
    Refresh();
}

void cMapMenu::Refresh() {
    const SaveHero& hero = Hero();
    Point(pointed_.empty() ? hero.location : pointed_);
    const bool points = hero.skill_points > 0;
    Show("butt_levelup", points);  // [Hypothesis] as in the single player menu: the green "+" inside the glow
    Show("gp_levelup", points);
    Show("icon_levelup", points);
    Show("gp_levelup_bg", points);
    for (std::size_t i = 0; i < kActiveQuests; ++i) {
        const std::string button = "butt_quest" + std::to_string(i);
        Show(button, i < hero.active_quests.size());
        // [Verified in game] the row's icon is that of the quest type (`Data icon`), not the fixed one of the file;
        // empty rows have the chalice.
        Widget* widget = Layout().Find(button);
        if (widget) widget->graphic = "asset_qbutt0";
        if (i >= hero.active_quests.size() || !Game().quests) continue;
        const std::string code(hero.active_quests[i].begin(), hero.active_quests[i].begin() + 4);
        for (const QuestData& quest : *Game().quests) {
            if (quest.code != code) continue;
            if (widget) widget->graphic = "asset_qbutt" + std::to_string(quest.icon);
        }
    }
}

void cMapMenu::Point(const std::string& place) {
    pointed_ = place;
    SetText("str_name", place.empty() ? "" : Game().Text(PlaceKey(place, "NAME")));
    SetText("str_description", place.empty() ? "" : Game().Text(PlaceKey(place, "DESC")));
}

void cMapMenu::Choose(const std::string& place) {
    const SaveHero& hero = Hero();
    if (place == hero.location) {
        Stack().Open(std::make_unique<cCampaignPopupMenu>(hero_, place));
    } else if (!Game().map || PlaceVisible(hero, *Game().map, place)) {
        Stack().Ask({MenuRequest::Kind::Travel, hero_, place});
    }
}

void cMapMenu::OnCommand(int id) {
    cMenuStack& stack = Stack();
    if (id == 60) {
        stack.Open(std::make_unique<cPauseMenu>());
    } else if (id == 30) {
        stack.Open(std::make_unique<cHeroDetailsMenu>(hero_));
    } else if (id == 15) {
        if (Hero().skill_points > 0) stack.Open(std::make_unique<cLevelUpMenu>(hero_));
    } else if (id >= 20 && id < 24) {
        const SaveHero& hero = Hero();
        const std::size_t slot = static_cast<std::size_t>(id - 20);
        if (slot >= hero.active_quests.size() || !Game().quests) return;
        const std::string code(hero.active_quests[slot].begin(), hero.active_quests[slot].begin() + 4);
        for (const QuestData& quest : *Game().quests) {
            if (quest.code != code) continue;
            const QuestStatus status = Game().quest_status ? Game().quest_status(hero_, code) : QuestStatus{};
            stack.Open(std::make_unique<cQuestInfoMenu>(hero_, quest, status));
            break;
        }
    }
}

void cCampaignPopupMenu::OnOpen() {
    static const std::vector<Rumor> kNoRumors;
    static const std::vector<RuneSite> kNoSites;
    static const WorldMap kNoMap;
    const SaveHero& hero = Game().heroes.at(static_cast<std::size_t>(hero_));
    const std::vector<PlaceQuest> quests =
        Game().quest_actions ? Game().quest_actions(hero_, place_) : std::vector<PlaceQuest>{};
    const auto actions = PlaceActions(hero, Game().map ? *Game().map : kNoMap,
                                      Game().rumors ? *Game().rumors : kNoRumors,
                                      Game().rune_sites ? *Game().rune_sites : kNoSites, place_,
                                      !quests.empty());
    entries_.clear();
    for (const PlaceAction action : actions) {
        const char* key = "";
        switch (action) {
            case PlaceAction::Citadel: key = "[YOURCASTLE]"; break;
            case PlaceAction::Siege: key = "[SIEGE]"; break;
            case PlaceAction::GetQuests: key = "[GETQUESTS]"; break;
            case PlaceAction::Tavern: key = "[TAVERN]"; break;
            case PlaceAction::Shop: key = "[SHOP]"; break;
            case PlaceAction::Inventory: key = "[HEROINVENTORY]"; break;
            case PlaceAction::QuestStep: break;  // below
            case PlaceAction::SeekRune: key = "[SEARCHFORRUNES]"; break;
        }
        // [Read] 0x00172e28: one entry for every quest in progress that has something to do here.
        if (action == PlaceAction::QuestStep) {
            for (const PlaceQuest& found : quests) entries_.push_back({action, false, Game().Text(found.label), found.quest});
        } else {
            entries_.push_back({action, false, Game().Text(key), {}});
        }
    }
    entries_.push_back({PlaceAction::Inventory, true, Game().Text("[CANCEL]"), {}});
}

void cCampaignPopupMenu::OnCommand(int index) {
    if (index < 0 || index >= static_cast<int>(entries_.size())) return;
    const Entry entry = entries_[static_cast<std::size_t>(index)];
    cMenuStack& stack = Stack();
    const int hero = hero_;
    const std::string place = place_;
    Close();
    if (entry.cancel) return;
    switch (entry.action) {
        case PlaceAction::Citadel: stack.Open(std::make_unique<cCityMenu>(hero)); break;
        case PlaceAction::Siege: stack.Ask({MenuRequest::Kind::Siege, hero, place}); break;
        case PlaceAction::GetQuests: stack.Open(std::make_unique<cGetQuestMenu>(hero, place)); break;
        case PlaceAction::Tavern: stack.Open(std::make_unique<cTavernMenu>(hero, place)); break;
        case PlaceAction::Shop: stack.Open(std::make_unique<cShopMenu>(hero)); break;
        case PlaceAction::Inventory: stack.Open(std::make_unique<cHeroDetailsMenu>(hero)); break;
        case PlaceAction::QuestStep:
            stack.Ask({MenuRequest::Kind::QuestStep, hero, place, false, -1, entry.quest});
            break;
        case PlaceAction::SeekRune: stack.Ask({MenuRequest::Kind::SeekRune, hero, place}); break;
    }
}

}  // namespace wargstone
