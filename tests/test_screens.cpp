// Le schermate: apertura, fuoco del pad e comandi, sui file di disposizione veri.
#include <cstdio>
#include <cstdlib>
#include <filesystem>

#include "menus/cLevelUpMenu.hpp"
#include "menus/cMainMenu.hpp"
#include "menus/cMessageMenu.hpp"
#include "menus/cOptionsMenu.hpp"
#include "menus/cPauseMenu.hpp"
#include "menus/cSinglePlayerMenu.hpp"

using namespace wargstone;

#define CHECK(condition) \
    do { \
        if (!(condition)) { std::printf("riga %d: %s\n", __LINE__, #condition); std::exit(1); } \
    } while (0)

namespace {

bool Has(const std::vector<MenuRequest>& requests, MenuRequest::Kind kind, const std::string& screen = "") {
    for (const MenuRequest& request : requests) {
        if (request.kind == kind && request.screen == screen) return true;
    }
    return false;
}

void MainAndSinglePlayer(const std::string& folder) {
    MenuGame game;
    cMenuStack stack(game, LoadFrom(folder));
    stack.Open(std::make_unique<cMainMenu>());
    CHECK(stack.Top()->Name() == "MainMenu" && stack.Top()->Focus() == "butt_singleplayer");
    stack.Move("down");
    CHECK(stack.Top()->Focus() == "butt_multiplayer");
    stack.Activate();  // senza eroi: avviso
    CHECK(stack.Top()->Name() == "MessageMenu" && stack.size() == 2);
    CHECK(stack.Press("butt_okay") && stack.Top()->Name() == "MainMenu");

    SaveHero first;
    first.name = u"Primo";
    SaveHero second = first;
    second.name = u"Secondo";
    second.skill_points = 4;
    second.location = "CBAR";
    game.heroes = {first, second};
    game.last_hero = u"Secondo";
    stack.Press("butt_singleplayer");
    auto* single = dynamic_cast<cSinglePlayerMenu*>(stack.Top());
    CHECK(single && stack.size() == 1 && single->Hero() == 1 && single->Focus() == "butt_quest");
    cMenu& layout = single->Layout();
    CHECK(layout.Find("gp_levelup")->visible && !layout.Find("butt_prevhero")->visible);
    CHECK(layout.Find("drop_difficulty")->selection == 1);
    CHECK(stack.Button("right_bumper") && single->Hero() == 0 && game.last_hero == u"Primo");
    CHECK(!layout.Find("gp_levelup")->visible && !stack.Button("y"));
    CHECK(stack.Button("left_bumper") && single->Hero() == 1);

    stack.Press("butt_citadel");  // in una città non conquistata
    CHECK(stack.Top()->Name() == "MessageMenu");
    stack.Press("butt_okay");
    game.heroes[1].places.push_back({'C', 'B', 'A', 'R', 1});
    CHECK(CanEnterCitadel(game.heroes[1]));
    stack.Press("butt_citadel");
    stack.Press("butt_shop");
    auto requests = stack.TakeRequests();
    CHECK(Has(requests, MenuRequest::Kind::OpenScreen, "CityMenu") &&
          Has(requests, MenuRequest::Kind::OpenScreen, "ShopMenu"));

    game.damaged = {false, true};
    stack.Press("butt_quest");
    CHECK(stack.Top()->Name() == "MessageMenu");
    stack.Press("butt_okay");

    stack.Press("butt_deletehero");
    CHECK(stack.Top()->Name() == "YesNoMenu");
    stack.Press("butt_no");
    CHECK(game.heroes.size() == 2);
    stack.Press("butt_deletehero");
    stack.Press("butt_yes");
    CHECK(game.heroes.size() == 1 && single->Hero() == 0);
    CHECK(Has(stack.TakeRequests(), MenuRequest::Kind::SaveHeroes));
    stack.Press("butt_instantaction");
    CHECK(stack.size() == 0 && Has(stack.TakeRequests(), MenuRequest::Kind::InstantBattle));
}

void OptionsAndPause(const std::string& folder) {
    MenuGame game;
    cMenuStack stack(game, LoadFrom(folder));
    stack.Open(std::make_unique<cPauseMenu>());
    CHECK(stack.Top()->Layout().Find("butt_quit")->text == "[EXITGAME]");
    stack.Press("butt_settings");
    cMenu& layout = stack.Top()->Layout();
    CHECK(stack.Top()->Name() == "OptionsMenu" && !layout.Find("butt_rescan")->visible);
    CHECK(layout.Find("drop_sfx")->selection == 4 && layout.Find("drop_sfx")->items.size() == 6);
    stack.Top()->OnSelect(10, 1);
    stack.Top()->OnSelect(21, 0);
    CHECK(game.options.sfx_volume == 1 && !game.options.rumble);
    stack.Top()->OnCommand(0);
    CHECK(game.options.sfx_volume == 4 && !game.options.rumble && stack.Top()->Name() == "PauseMenu");
    stack.Press("butt_quit");
    stack.Press("butt_yes");
    CHECK(stack.size() == 0 && Has(stack.TakeRequests(), MenuRequest::Kind::LeaveGame));
}

void SkillScreens(const std::string& folder) {
    MenuGame game;
    ProfessionData profession;
    profession.code = "PDRU";
    profession.skill_cost = {1, 2, 3, 1, 2, 3, 1};
    game.professions["PDRU"] = profession;
    SaveHero hero;
    hero.profession = "PDRU";
    hero.level = 3;
    hero.gold = 2000;
    hero.skill_points = 3;
    game.heroes = {hero};
    cMenuStack stack(game, LoadFrom(folder));
    stack.Open(std::make_unique<cLevelUpMenu>(0));
    cMenu& layout = stack.Top()->Layout();
    CHECK(!layout.Find("butt_minus0")->enabled && layout.Find("butt_skill1")->enabled);
    stack.Press("butt_skill1");
    CHECK(game.heroes[0].skills[1] == 1 && game.heroes[0].skill_points == 1);
    CHECK(!layout.Find("butt_skill1")->enabled && !stack.Press("butt_skill2"));
    stack.Press("butt_minus1");
    CHECK(game.heroes[0].skills[1] == 0 && game.heroes[0].skill_points == 3 && !stack.Press("butt_minus1"));

    stack.Open(std::make_unique<cBuyStatsMenu>(0));
    stack.Press("butt_skill0");
    CHECK(game.heroes[0].skills[0] == 1 && game.heroes[0].gold == 2000 - TemplePrice(0));
    CHECK(game.heroes[0].skill_purchases == 1 && game.heroes[0].skill_points == 3);
}

}  // namespace

int main() {
    const std::string folder = "analysis/pak/Assets/Screens/ps2";
    if (!std::filesystem::exists(folder)) {
        std::printf("dati non estratti: controllo saltato\n");
        return 0;
    }
    MainAndSinglePlayer(folder);
    OptionsAndPause(folder);
    SkillScreens(folder);
    std::printf("schermate: tutto bene\n");
    return 0;
}
