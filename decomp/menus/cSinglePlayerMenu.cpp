#include "cSinglePlayerMenu.hpp"

#include <algorithm>

#include "cChooseOpponentMenu.hpp"
#include "cCityMenu.hpp"
#include "cCreateHeroMenu.hpp"
#include "cHeroDetailsMenu.hpp"
#include "cLevelUpMenu.hpp"
#include "cMainMenu.hpp"
#include "cMessageMenu.hpp"
#include "cTavernMenu.hpp"

namespace wargstone {

bool CanEnterCitadel(const SaveHero& hero) {
    if (hero.location.empty()) return true;
    for (const auto& place : hero.places) {
        if (std::equal(hero.location.begin(), hero.location.end(), place.begin())) return place[4] != 0;
    }
    return false;
}

void cSinglePlayerMenu::OpenOn(cMenuStack& stack) {
    stack.Open(std::make_unique<cSinglePlayerMenu>());
    if (stack.Game().heroes.empty()) stack.Open(std::make_unique<cCreateHeroMenu>());
}

void cSinglePlayerMenu::OnOpen() {
    SetItems("drop_timelimit",
             {"[TIMELIMIT0]", "[TIMELIMIT1]", "[TIMELIMIT2]", "[TIMELIMIT3]", "[TIMELIMIT4]"}, Game().time_limit);
    SetItems("drop_difficulty", {"[AILEVEL0]", "[AILEVEL1]", "[AILEVEL2]"}, Game().difficulty);
    // [Verified] with the pad L1 and R1 are used: the on-screen arrows are hidden.
    Show("butt_prevhero", false);
    Show("butt_nexthero", false);
    Show("butt_levelup", false);
    Show("gp_levelup", false);
    Show("icon_levelup", false);
    const std::vector<SaveHero>& heroes = Game().heroes;
    if (heroes.empty()) return;
    int chosen = 0;
    for (std::size_t i = 0; i < heroes.size(); ++i) {
        if (heroes[i].name == Game().last_hero) chosen = static_cast<int>(i);
    }
    Select(chosen);
}

void cSinglePlayerMenu::Select(int hero) {
    if (hero < 0 || hero >= static_cast<int>(Game().heroes.size())) return;
    hero_ = hero;
    SaveHero& chosen = Game().heroes[static_cast<std::size_t>(hero)];
    Game().last_hero = chosen.name;
    // [Read]: the levels in arrears are taken here.
    const auto profession = Game().professions.find(chosen.profession);
    if (profession != Game().professions.end()) chosen.LevelUp(profession->second);
    const bool points = chosen.skill_points >= 1;
    Show("butt_levelup", points);  // [Verified in game] the green "+" in the glow
    Show("gp_levelup", points);
    Show("icon_levelup", points);
}

void cSinglePlayerMenu::OnFocusBack() {
    const std::vector<SaveHero>& heroes = Game().heroes;
    if (heroes.empty()) return;
    int chosen = std::clamp(hero_, 0, static_cast<int>(heroes.size()) - 1);
    for (std::size_t i = 0; i < heroes.size(); ++i) {
        if (heroes[i].name == Game().last_hero) chosen = static_cast<int>(i);
    }
    Select(chosen);
}

void cSinglePlayerMenu::OnSelect(int id, int index) {
    if (id == 0x19) Game().time_limit = index;
    if (id == 0x1a) Game().difficulty = index;
    Stack().Ask({MenuRequest::Kind::SaveSettings});
}

void cSinglePlayerMenu::OnCommand(int id) {
    cMenuStack& stack = Stack();
    MenuGame& game = Game();
    const int hero = hero_;
    const int count = static_cast<int>(game.heroes.size());
    if (id == 0) {
        Close();
        stack.Open(std::make_unique<cMainMenu>());
        return;
    }
    if (id == 4) {
        stack.Open(std::make_unique<cCreateHeroMenu>());
        return;
    }
    if (id == 10 || id == 11) {
        if (count > 0) Select((hero + (id == 10 ? count - 1 : 1)) % count);
        return;
    }
    if (id == 100) {
        stack.Open(std::make_unique<cYesNoMenu>("[QUIT]", "[QUITCONFIRM]", [&stack](bool yes) {
            if (yes) stack.Ask({MenuRequest::Kind::Quit});
        }));
        return;
    }
    if (hero < 0) return;
    if (id == 5) {
        stack.Open(std::make_unique<cYesNoMenu>("[DELETEHERO]", "[DELETEHEROCONFIRM]", [this, hero](bool yes) {
            if (!yes) return;
            MenuGame& now = Game();
            now.heroes.erase(now.heroes.begin() + hero);
            if (hero < static_cast<int>(now.damaged.size())) now.damaged.erase(now.damaged.begin() + hero);
            Stack().Ask({MenuRequest::Kind::SaveHeroes});
            hero_ = -1;
            if (now.heroes.empty()) {
                cMenuStack& menus = Stack();
                Close();
                menus.Open(std::make_unique<cMainMenu>());
            } else {
                Select(0);
            }
        }));
        return;
    }
    if (hero < static_cast<int>(game.damaged.size()) && game.damaged[static_cast<std::size_t>(hero)]) {
        stack.Open(std::make_unique<cMessageMenu>("[DAMAGEDHEROFILE0]", "[DAMAGEDHEROFILE1]"));
        return;
    }
    switch (id) {
        case 1:
            Close();
            stack.Ask({MenuRequest::Kind::StartQuest, hero});
            break;
        case 2:
            Close();
            stack.Ask({MenuRequest::Kind::InstantBattle, hero});
            break;
        case 3: stack.Open(std::make_unique<cShopMenu>(hero)); break;
        case 6: stack.Open(std::make_unique<cChooseOpponentMenu>(hero)); break;
        case 7:
            if (CanEnterCitadel(game.heroes[static_cast<std::size_t>(hero)])) {
                stack.Open(std::make_unique<cCityMenu>(hero));
            } else {
                stack.Open(std::make_unique<cMessageMenu>("[YOURCASTLE_ERR0]", "[YOURCASTLE_ERR1]"));
            }
            break;
        case 15:
            if (game.heroes[static_cast<std::size_t>(hero)].skill_points > 0) {
                stack.Open(std::make_unique<cLevelUpMenu>(hero));
            }
            break;
        case 16: stack.Open(std::make_unique<cHeroDetailsMenu>(hero)); break;
        default: break;
    }
}

}  // namespace wargstone
