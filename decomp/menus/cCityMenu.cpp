#include "cCityMenu.hpp"

#include <algorithm>

#include "cLevelUpMenu.hpp"
#include "cMessageMenu.hpp"
#include "cSelectMenu.hpp"

namespace wargstone {

namespace {

// [Read] table at 0x002c01b0 (entries of 0x20 bytes: +0x14 how many, +0x18 the names): the figures of each building,
// which do not follow its index (the Towers and the Statues have two).
const std::vector<const char*> kPictures[kBuildings] = {
    {"icon_bld0"}, {"icon_bld2"}, {"icon_bld3"}, {"icon_bld1"}, {"icon_bld5"},
    {"icon_bld6"}, {"icon_bld7a", "icon_bld7b"}, {"icon_bld8"}, {"icon_bld4a", "icon_bld4b"}};

// Quadratic Bézier curve between three values, over the time of the construction animation.
float Bezier(float from, float control, float to, float seconds) {
    const float t = std::clamp(seconds / BuildEffect::kSeconds, 0.0f, 1.0f);
    return (1 - t) * (1 - t) * from + 2 * t * (1 - t) * control + t * t * to;
}

}  // namespace

float BuildEffect::Scale(float seconds) { return Bezier(1, 2, 2.5f, seconds); }
float BuildEffect::Alpha(float seconds) { return Bezier(255, 80, 0, seconds) / 255; }
BuildEffect::Rect BuildEffect::Place(int x, int y, int source_width, int source_height, float scale) {
    const int width = static_cast<int>(source_width * scale);
    const int height = static_cast<int>(source_height * scale);
    return {x - (width - source_width) / 2, y - (height - source_height) / 2, width, height};
}

const std::vector<const char*>& cCityMenu::Pictures(Building building) {
    return kPictures[static_cast<int>(building)];
}

// [Verified in game] after a purchase at the Temple the city is redrawn with the generic line (0x001058b0).
void cCityMenu::ShowGeneralHelp() {
    SetText("str_help", Game().Text("[BLDHELP_1]"));
    SetText("str_gold", Format("[YOUHAVEGOLD]", Hero().gold));
}

SaveHero& cCityMenu::Hero() { return Game().heroes.at(static_cast<std::size_t>(hero_)); }

void cCityMenu::OnOpen() { Refresh(); }

void cCityMenu::OnFocusBack() {
    if (offered_.empty()) SetFocus("butt_forge");  // with buildings still to erect it is not verified
    // [Verified in game] the help line stays that of the screen just closed.
    const Widget* help = Layout().Find("str_help");
    const std::string before = help ? help->text : std::string();
    Refresh();
    if (!before.empty()) SetText("str_help", before);
}

void cCityMenu::Refresh() {
    const SaveHero& hero = Hero();
    offered_ = Unbuilt(hero);
    // [Hypothesis] the file does not state the initial button (and with everything built the first is hidden).
    if (Focus().empty() || (offered_.empty() && Focus().rfind("butt_build", 0) == 0)) {
        SetFocus(offered_.empty() ? "butt_forge" : "butt_build0");
    }
    // [Read] the figures are shown until the building is built.
    for (int i = 0; i < kBuildings; ++i) {
        for (const char* picture : kPictures[i]) Show(picture, !IsBuilt(hero, static_cast<Building>(i)));
    }
    for (int i = 0; i < kBuildings; ++i) {
        const std::string number = std::to_string(i);
        const bool used = i < static_cast<int>(offered_.size());
        Show("butt_build" + number, used);
        // The link (long or short) towards the required building, if not yet built.
        Show("icon_connS" + number, false);
        Show("icon_connL" + number, false);
        if (!used) continue;
        const Building building = offered_[static_cast<std::size_t>(i)];
        SetText("butt_build" + number, Game().Text(Info(building).name));
        Enable("butt_build" + number, CanBuild(hero, building));
        // [Read] 0x001067d0 (table at 0x002c01b0): the second column of the button is the cost.
        if (Widget* button = Layout().Find("butt_build" + number)) {
            button->attributes["text2"] = std::to_string(Info(building).cost);
        }
    }
    Describe();
    bool previous_linked = false;
    for (std::size_t i = 0; i < offered_.size(); ++i) {
        const int required = Info(offered_[i]).requires_building;
        const bool missing = required >= 0 && !IsBuilt(hero, static_cast<Building>(required));
        if (missing) {
            Show((previous_linked ? "icon_connL" : "icon_connS") + std::to_string(i), true);
            previous_linked = true;
        } else {
            previous_linked = false;
        }
    }
    Enable("butt_forge", IsBuilt(hero, Building::Forge));
    Enable("butt_research", IsBuilt(hero, Building::MageTower) && !hero.captured.empty());
    Enable("butt_train", IsBuilt(hero, Building::Stable) && !hero.mounts.empty());
    Enable("butt_improve", IsBuilt(hero, Building::Temple));
}

// [Verified in game] above the description of the chosen button and below the gold. [Hypothesis] the HELP0 entries
// (missing building) and the descriptions of the buildings to erect: in the game tried everything is built.
void cCityMenu::Describe() {
    static const struct {
        const char* button;
        const char* key;
        Building needed;
    } kActivities[] = {{"butt_forge", "[FORGEITEMS_HELP", Building::Forge},
                       {"butt_research", "[RESEARCHSPELLS_HELP", Building::MageTower},
                       {"butt_train", "[TRAINMOUNTS_HELP", Building::Stable},
                       {"butt_improve", "[IMPROVESTATS_HELP", Building::Temple}};
    std::string text = Game().Text(offered_.empty() ? "[BLDHELP_1]" : "[BLDHELP_0]");
    for (const auto& activity : kActivities) {
        if (Focus() == activity.button) {
            text = Game().Text(activity.key + std::string(IsBuilt(Hero(), activity.needed) ? "1]" : "0]"));
        }
    }
    for (std::size_t i = 0; i < offered_.size(); ++i) {
        if (Focus() == "butt_build" + std::to_string(i)) text = Game().Text(Info(offered_[i]).help);
    }
    SetText("str_help", text);
    SetText("str_gold", Format("[YOUHAVEGOLD]", Hero().gold));
}

void cCityMenu::OnCommand(int id) {
    cMenuStack& stack = Stack();
    if (id >= 10 && id < 10 + static_cast<int>(offered_.size())) {
        const Building building = offered_[static_cast<std::size_t>(id - 10)];
        const auto profession = Game().professions.find(Hero().profession);
        const bool female = profession != Game().professions.end() && profession->second.Female(Hero().portrait_variant);
        const BuildResult result = Build(Hero(), building, female);
        if (!result.built) return;
        stack.Sound("snd_buy");  // [Read] cCityMenu::vf11
        built_ = building;       // [Read] 0x00105dc4 starts the animation (0x00107118)
        stack.Ask({MenuRequest::Kind::SaveHeroes, hero_});
        Refresh();
        if (building == Building::Statues) {
            stack.Open(std::make_unique<cMessageMenu>(female ? "[HAIL_THE_KING0a]" : "[HAIL_THE_KING0]",
                                                      female ? "[HAIL_THE_KING1a]" : "[HAIL_THE_KING1]"));
        } else if (building == Building::Forge) {
            stack.Open(std::make_unique<cMessageMenu>("[RUNESANDITEMS]", "[RUNESANDITEMS_HELP]"));
        }
        return;
    }
    switch (id) {
        case 1:
            stack.Ask({MenuRequest::Kind::SaveHeroes, hero_});
            Close();
            break;
        case 5: {
            const auto& inventory = Hero().inventory;
            const auto forged = std::count_if(inventory.begin(), inventory.end(), [](const SaveEntry& entry) {
                return !entry.code.empty() && entry.code[0] == 'J';
            });
            if (forged < kForgedItemLimit) {
                stack.Open(std::make_unique<cSelectRuneMenu>(hero_));
            } else {
                stack.Open(std::make_unique<cMessageMenu>("[MAXRUNEITEM0]", "[MAXRUNEITEM1]"));
            }
            break;
        }
        case 6: stack.Open(std::make_unique<cSelectSpellMenu>(hero_)); break;
        case 7: stack.Open(std::make_unique<cSelectMountMenu>(hero_)); break;
        case 8: stack.Open(std::make_unique<cBuyStatsMenu>(hero_)); break;
        default: break;
    }
}

}  // namespace wargstone
