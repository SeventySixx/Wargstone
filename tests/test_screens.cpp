// The screens: opening, pad focus and commands, on the real layout files.
#include <cstdio>
#include <cstdlib>
#include <filesystem>

#include "menus/cChooseOpponentMenu.hpp"
#include "menus/cCityMenu.hpp"
#include "menus/cCompanionMenu.hpp"
#include "menus/cConversationMenu.hpp"
#include "menus/cCreateHeroMenu.hpp"
#include "menus/cGameMenu.hpp"
#include "menus/cGetQuestMenu.hpp"
#include "menus/cHeroDetailsMenu.hpp"
#include "menus/cLevelUpMenu.hpp"
#include "menus/cMapMenu.hpp"
#include "menus/cMainMenu.hpp"
#include "menus/cMessageMenu.hpp"
#include "menus/cNoticeMenus.hpp"
#include "menus/cPuzzleMenus.hpp"
#include "menus/cOptionsMenu.hpp"
#include "menus/cPauseMenu.hpp"
#include "menus/cSelectMenu.hpp"
#include "menus/cSinglePlayerMenu.hpp"
#include "menus/cVictoryMenu.hpp"
#include "menus/cTavernMenu.hpp"

using namespace wargstone;

#define CHECK(condition) \
    do { \
        if (!(condition)) { std::printf("line %d: %s\n", __LINE__, #condition); std::exit(1); } \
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
    stack.Activate();  // without heroes: notice
    CHECK(stack.Top()->Name() == "MessageMenu" && stack.size() == 2);
    CHECK(stack.Press("gp_okay") && stack.Top()->Name() == "MainMenu");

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

    stack.Press("butt_citadel");  // in a city not conquered
    CHECK(stack.Top()->Name() == "MessageMenu");
    stack.Press("gp_okay");
    game.heroes[1].places.push_back({'C', 'B', 'A', 'R', 1});
    CHECK(CanEnterCitadel(game.heroes[1]));
    stack.Press("butt_citadel");
    CHECK(stack.Top()->Name() == "CityMenu");
    stack.Press("gp_done");
    stack.Press("butt_shop");
    CHECK(stack.Top()->Name() == "ShopMenu");
    stack.Press("gp_done");
    CHECK(stack.Top() == single);
    stack.TakeRequests();

    game.damaged = {false, true};
    stack.Press("butt_quest");
    CHECK(stack.Top()->Name() == "MessageMenu");
    stack.Press("gp_okay");

    stack.Press("butt_deletehero");
    CHECK(stack.Top()->Name() == "YesNoMenu");
    stack.Press("gp_no");
    CHECK(game.heroes.size() == 2);
    stack.Press("butt_deletehero");
    stack.Press("gp_yes");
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
    CHECK(stack.Top()->Focus() == "butt_resume");  // port: the pause opens on "Resume game"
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
    stack.Press("gp_yes");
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
    // From level 3 without items the level up advises the Shop, only once.
    stack.Open(std::make_unique<cLevelUpMenu>(0));
    CHECK(stack.size() == 2 && stack.Top()->Name() != "LevelUpMenu");
    stack.Close(stack.Top()->Name());
    CHECK(game.heroes[0].unknown_1a4 == 1);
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

void CityScreens(const std::string& folder) {
    WorldMap map;
    const std::vector<Rumor> rumors = {{"U002", "", false, 30}, {"U001", "", false, 10}};
    const ItemTable items = {{"IADO", 2, 100, 0}};
    std::vector<QuestData> quests(3);
    quests[0].code = "Q001"; quests[0].name_tag = "b"; quests[0].location = "CBAR";
    quests[1].code = "Q002"; quests[1].name_tag = "a"; quests[1].location = "CBAR"; quests[1].min_level = 9;
    quests[2].code = "Q003"; quests[2].name_tag = "c"; quests[2].location = "CBAR"; quests[2].important = true;
    quests[2].can_abandon = true;
    for (QuestData& quest : quests) quest.max_level = 1000;

    MenuGame game;
    game.map = &map;
    game.rumors = &rumors;
    game.items = &items;
    game.quests = &quests;
    SaveHero hero;
    hero.name = u"Primo";
    hero.gold = 450;
    game.heroes = {hero};
    cMenuStack stack(game, LoadFrom(folder));

    stack.Open(std::make_unique<cCityMenu>(0));
    cMenu& city = stack.Top()->Layout();
    CHECK(city.Find("butt_build8")->visible && !city.Find("butt_forge")->enabled);
    CHECK(city.Find("butt_build0")->enabled && !city.Find("butt_build1")->enabled);  // the Dungeon is needed
    CHECK(city.Find("icon_connS1")->visible && city.Find("icon_bld0")->visible);
    stack.Press("butt_build0");
    CHECK(game.heroes[0].gold == 200 && !city.Find("butt_build8")->visible && !city.Find("icon_bld0")->visible);
    // The construction animation is requested only once; the curves go from 1 to 2.5 and from solid to transparent.
    auto* builder = dynamic_cast<cCityMenu*>(stack.Top());
    CHECK(builder && builder->TakeBuilt() == static_cast<Building>(0) && !builder->TakeBuilt());
    CHECK(BuildEffect::Scale(0) == 1 && BuildEffect::Scale(BuildEffect::kSeconds) == 2.5f);
    CHECK(BuildEffect::Alpha(0) == 1 && BuildEffect::Alpha(BuildEffect::kSeconds) == 0);
    // Measurements taken from the game: the Forge (crop 133x89) starts in the widget's corner, as wide as the crop.
    const auto first = BuildEffect::Place(740, 404, 133, 89, 1);
    CHECK(first.x == 740 && first.y == 404 && first.width == 133 && first.height == 89);
    const auto later = BuildEffect::Place(740, 404, 133, 89, BuildEffect::Scale(0.02f));
    CHECK(later.width == 139 && later.x == 737);
    // The figures do not follow the building's index (table at 0x002c01b0): the Mage's Tower is the tall tower.
    CHECK(cCityMenu::Pictures(Building::MageTower).front() == std::string("icon_bld2"));
    CHECK(cCityMenu::Pictures(Building::Forge).front() == std::string("icon_bld1"));
    CHECK(cCityMenu::Pictures(Building::Statues).front() == std::string("icon_bld4a"));
    stack.Press("gp_done");
    CHECK(stack.size() == 0);

    game.heroes[0].gold = 20;
    stack.Open(std::make_unique<cTavernMenu>(0, "CBAR"));
    auto* tavern = dynamic_cast<cTavernMenu*>(stack.Top());
    CHECK(tavern->Rows().size() == 2 && tavern->Rows()[0]->code == "U001");
    CHECK(!stack.Press("butt_buy1") && stack.Press("butt_buy0"));
    CHECK(stack.Top()->Name() == "QuestMessageMenu" && game.heroes[0].gold == 10 && tavern->Rows().size() == 1);
    stack.Press("gp_okay");
    stack.Press("gp_done");
    CHECK(stack.size() == 0);

    game.heroes[0].gold = 500;
    stack.Open(std::make_unique<cShopMenu>(0));
    auto* shop = dynamic_cast<cShopMenu*>(stack.Top());
    CHECK(shop->buying() && shop->Layout().Find("str_title")->text == "[BUYITEMS]");
    if (shop->Rows().size() > 1) {
        // Row 0 is the header. Without gold nothing happens; with gold the confirmation depends on the requirement.
        game.heroes[0].gold = 0;
        stack.Press("butt_buy1");
        CHECK(stack.Top() == shop);
        game.heroes[0].gold = 100000;
        stack.Press("butt_buy1");
        const bool allowed = shop->Rows()[1].allowed;
        CHECK((stack.Top()->Name() == "YesNoMenu") == allowed);
        if (allowed) stack.Press("gp_no");
        game.heroes[0].gold = 500;
    }
    stack.Press("gp_mode");
    CHECK(!shop->buying() && shop->Layout().Find("str_noitems")->visible == shop->Rows().empty());
    stack.Press("gp_done");

    stack.Open(std::make_unique<cGetQuestMenu>(0, "CBAR"));
    auto* list = dynamic_cast<cGetQuestMenu*>(stack.Find("GetQuestMenu"));
    CHECK(list && list->Rows().size() == 3 && list->Rows()[0].quest->code == "Q003" && list->Rows()[2].locked);
    CHECK(stack.Top()->Name() == "GetQuestConfirmMenu");  // the sheet of the first opens by itself
    stack.Press("gp_okay");
    CHECK(stack.size() == 0 && QuestActive(game.heroes[0], "Q003"));

    stack.Open(std::make_unique<cQuestInfoMenu>(0, quests[2], QuestStatus{}));
    stack.Press("gp_abandon");
    stack.Press("gp_yes");
    CHECK(stack.size() == 0 && !QuestActive(game.heroes[0], "Q003"));
    stack.Open(std::make_unique<cGetQuestMenu>(0, "CXXX"));
    CHECK(stack.Top()->Name() == "MessageMenu" && stack.size() == 1);
}

void HeroAndOpponent(const std::string& folder) {
    const std::vector<CompanionData> companions = {{"NSER", "CBAR", 0, 30}};
    std::vector<MonsterData> monsters(3);
    monsters[0].code = "MAAA"; monsters[0].min_level = 10; monsters[0].max_level = 20;
    monsters[1].code = "MBOS"; monsters[1].max_level = 50; monsters[1].boss = true;
    monsters[2].code = "MBBB"; monsters[2].min_level = 1; monsters[2].max_level = 3;

    MenuGame game;
    game.monsters = &monsters;
    ProfessionData druid;
    druid.code = "PDRU";
    druid.start_city = "CBAR";
    druid.start_gold = 100;
    druid.portraits = {{"a.png", false, false}, {"b.png", true, false}};
    game.professions["PDRU"] = druid;
    game.random_name = [](bool female) { return std::u16string(female ? u"Ada" : u"Bo"); };
    cMenuStack stack(game, LoadFrom(folder));

    cSinglePlayerMenu::OpenOn(stack);
    auto* create = dynamic_cast<cCreateHeroMenu*>(stack.Top());
    CHECK(create && create->HeroName() == u"Bo");
    // Port: the name takes 15 letters at most, and fewer if they are too wide.
    const auto written = [&](char16_t letter) {
        create->BeginEdit();
        for (int i = 0; i < 20; ++i) create->Type(letter);
        create->EndEdit(true);
        const std::u16string name = create->HeroName();
        create->SetName(u"Bo");
        return name;
    };
    CHECK(written(u'a') == u"Bo" + std::u16string(13, u'a'));  // typed after the proposed name
    struct Wide : cTextMetrics {
        int Width(const std::string&, const std::string& text) const override { return 40 * static_cast<int>(text.size()); }
        int LineHeight(const std::string&) const override { return 20; }
    } wide;
    game.metrics = &wide;
    CHECK(written(u'W') == u"BoWWW");
    create->BeginEdit();
    create->StepLetter(1);  // a letter under the cursor, so that advancing adds letters too
    for (int i = 0; i < 20; ++i) create->Advance();
    create->EndEdit(true);
    CHECK(create->HeroName() == u"BoAAA");
    create->SetName(u"Bo");
    game.metrics = nullptr;
    stack.Press("gp_portraitnext");
    CHECK(create->HeroName() == u"Ada");
    stack.Press("gp_okay");
    CHECK(game.heroes.size() == 1 && game.heroes[0].location == "CBAR" && game.heroes[0].gold == 100);
    auto* single = dynamic_cast<cSinglePlayerMenu*>(stack.Top());
    CHECK(single && single->Hero() == 0);

    stack.Press("butt_chooseopponent");
    auto* choose = dynamic_cast<cChooseOpponentMenu*>(stack.Top());
    CHECK(choose && choose->Chosen()->monster->code == "MBBB" && choose->Chosen()->difficulty == 2);
    stack.Press("gp_next");
    CHECK(choose->Chosen()->monster->code == "MAAA" && choose->Chosen()->difficulty == 4);
    stack.TakeRequests();
    stack.Press("gp_okay");
    const auto requests = stack.TakeRequests();
    CHECK(stack.size() == 0 && requests.size() == 1 && requests[0].screen == "MAAA" && requests[0].scale);

    AddCompanion(game.heroes[0], "NSER");
    stack.Open(std::make_unique<cCompanionMenu>(0, companions[0]));
    CHECK(stack.Top()->Layout().Find("gp_action")->text == "[REMOVE]");
    stack.Press("gp_action");
    CHECK(stack.Top()->Name() == "DepartureMenu");
    stack.Press("gp_yes");
    CHECK(stack.size() == 0 && !CompanionSelected(game.heroes[0], "NSER"));
    stack.Open(std::make_unique<cCompanionMenu>(0, companions[0]));
    stack.Press("gp_action");  // is at their home: comes back
    CHECK(CompanionSelected(game.heroes[0], "NSER"));
}

void CitadelChoices(const std::string& folder) {
    std::vector<MonsterData> monsters(1);
    monsters[0].code = "MAAA";
    monsters[0].teaches = {"SAAA"};
    SpellTable spells;
    Spell spell;
    spell.code = "SAAA";
    spell.score = 600;
    spells.Add(spell);
    RuneTable runes;
    runes.Add(RuneTable::Base{'A', 1, "UAAA", 200, 1});
    runes.Add(RuneTable::Modifier{'B', 0, 1, 0, 1, "UBBB", 100, 1});
    runes.Add(RuneTable::Power{'C', 1, "UCCC", 0, 1});

    MenuGame game;
    game.monsters = &monsters;
    game.spells = &spells;
    game.runes = &runes;
    SaveHero hero;
    hero.captured = {{"MAAA", 0}};
    hero.mounts = {{"MAAA", 4}};
    hero.runes = {"UCCC", "UAAA", "UBBB"};
    game.heroes = {hero};
    cMenuStack stack(game, LoadFrom(folder));

    stack.Open(std::make_unique<cSelectSpellMenu>(0));
    auto* study = dynamic_cast<cSelectSpellMenu*>(stack.Top());
    CHECK(study && study->Rows().size() == 1 && study->Rows()[0].value == 2);
    stack.Press("gp_okay");
    auto requests = stack.TakeRequests();
    CHECK(stack.size() == 0 && requests.size() == 1 && requests[0].screen == "SAAA");

    stack.Open(std::make_unique<cSelectRuneMenu>(0));
    auto* forge = dynamic_cast<cSelectRuneMenu*>(stack.Top());
    // Three headers and one rune per type; none is chosen until it is chosen.
    CHECK(forge && forge->Rows().size() == 6 && forge->Rows()[1].code == "UAAA" && !forge->Recipe());
    CHECK(!stack.Press("butt_list0") && stack.Press("butt_list1") && !forge->Recipe());
    CHECK(stack.Press("butt_list3") && stack.Press("butt_list5") && forge->Recipe());
    CHECK(forge->Recipe()->item == "JABC" && forge->Recipe()->difficulty == 300);
    stack.Press("gp_okay");
    requests = stack.TakeRequests();
    CHECK(requests.size() == 1 && requests[0].kind == MenuRequest::Kind::ForgeItem);

    // The sounds requested by the screens: they are emptied when the program takes them.
    stack.Sound("snd_buy");
    CHECK(stack.TakeSounds().back() == "snd_buy" && stack.TakeSounds().empty());

    // The item already owned: a question, and only with "Yes" you play anyway.
    game.heroes[0].AddItem("JABC");
    stack.Open(std::make_unique<cSelectRuneMenu>(0));
    CHECK(stack.Press("butt_list1") && stack.Press("butt_list3") && stack.Press("butt_list5"));
    stack.Press("gp_okay");
    CHECK(stack.Top()->Name() == "YesNoMenu" && stack.Press("gp_no"));
    CHECK(stack.TakeRequests().empty() && stack.Top()->Name() == "SelectRuneMenu");
    stack.Press("gp_okay");
    stack.Press("gp_yes");
    requests = stack.TakeRequests();
    CHECK(stack.size() == 0 && requests.size() == 1 && requests[0].kind == MenuRequest::Kind::ForgeItem);

    stack.Open(std::make_unique<cSelectMountMenu>(0));
    stack.Press("gp_okay");
    CHECK(stack.Top()->Name() == "YesNoMenu");
    stack.Press("gp_yes");
    requests = stack.TakeRequests();
    CHECK(requests.size() == 1 && requests[0].kind == MenuRequest::Kind::TrainMount && requests[0].screen == "MAAA");
}

void EndOfBattle(const std::string& folder) {
    cHiScoreTable single;
    HiScoreEntry entry;
    entry.score = 448;
    entry.name = u"Forthas";
    entry.level = 1;
    CHECK(single.Add(entry));
    MenuGame game;
    game.records[0] = &single;
    game.professions["PDRU"] = ProfessionData{};
    SaveHero hero;
    hero.profession = "PDRU";
    hero.skill_points = 4;
    hero.inventory = {{"IAAA", 1}};
    game.heroes = {hero};
    cMenuStack stack(game, LoadFrom(folder));

    BattleSummary summary;
    summary.gold = 12;
    summary.level_up = true;
    summary.score = 448;
    stack.Open(std::make_unique<cVictoryMenu>(0, summary));
    cMenu& layout = stack.Top()->Layout();
    CHECK(layout.Find("str_gold")->text == "+12" && layout.Find("gp_continue")->text == "[LEVELUP]");
    stack.Press("gp_continue");
    CHECK(stack.Top()->Name() == "LevelUpMenu" && stack.size() == 1);
    stack.Press("gp_done");
    stack.Open(std::make_unique<cHiScoreMenu>());
    cMenu& records = stack.Top()->Layout();
    CHECK(records.Find("str_rec101")->text == "0448" && records.Find("str_rec102")->text == "Forthas");
    CHECK(records.Find("str_rec111")->text == "[NOENTRY]");
    stack.Press("gp_done");
    CHECK(stack.Top()->Name() == "MainMenu" && stack.Top()->Focus() == "butt_bhiscore");
}

void Inventory(const std::string& folder) {
    const ItemTable items = {{"IAAA", 2, 10, 0}, {"IBBB", 2, 10, 0}};
    MenuGame game;
    game.items = &items;
    SaveHero hero;
    hero.inventory = {{"IAAA", 1}, {"IBBB", 0}};
    for (int i = 0; i < 7; ++i) {
        ClassSpell spell;
        spell.code = "S00" + std::to_string(i);
        spell.unlocked = true;
        spell.equipped = i < 6;
        hero.class_spells.push_back(spell);
    }
    game.heroes = {hero};
    cMenuStack stack(game, LoadFrom(folder));
    stack.Open(std::make_unique<cHeroDetailsMenu>(0));
    auto* details = dynamic_cast<cHeroDetailsMenu*>(stack.Top());
    CHECK(details && details->Rows().size() == 3 && details->Rows()[0].heading);
    CHECK(!stack.Press("chk_0") && stack.Press("chk_2"));
    CHECK(game.heroes[0].inventory[0].value == 0 && game.heroes[0].inventory[1].value == 1);
    stack.Press("gp_nextmode");
    CHECK(details->Tab() == HeroTab::Spells);
    stack.Press("chk_6");  // six already chosen
    CHECK(!game.heroes[0].class_spells[6].equipped);
    stack.Press("chk_0");
    stack.Press("chk_6");
    CHECK(!game.heroes[0].class_spells[0].equipped && game.heroes[0].class_spells[6].equipped);
    stack.Press("gp_prevmode");
    stack.Press("gp_prevmode");
    CHECK(details->Tab() == HeroTab::Awards);
    stack.Press("gp_close");
    CHECK(stack.size() == 0);
}

void Notices(const std::string& folder) {
    MenuGame game;
    SaveHero hero;
    hero.mounts = {{"MAAA", 8}};
    hero.mount = 0;
    game.heroes = {hero};
    cMenuStack stack(game, LoadFrom(folder));
    int chosen = -1;
    cMonsterInfoMenu::Setup setup;
    setup.source = cMonsterInfoMenu::Source::Encounter;
    setup.monster = "MBBB";
    setup.level = 5;
    stack.Open(std::make_unique<cMonsterInfoMenu>(
        0, setup, [&](cMonsterInfoMenu::Choice choice) { chosen = static_cast<int>(choice); }));
    CHECK(!stack.Press("gp_capture") && stack.Press("gp_avoid"));
    CHECK(chosen == static_cast<int>(cMonsterInfoMenu::Choice::Avoid) && stack.size() == 0);

    bool continued = false;
    stack.Open(std::make_unique<cQuestRewardMenu>("t", "m", std::vector<RewardRow>{{RewardRow::Kind::Gold, "", "+10"}},
                                                  [&] { continued = true; }));
    CHECK(stack.Press("gp_done") && continued);
    stack.Open(std::make_unique<cTutorialMenu>());
    CHECK(stack.Press("gp_button_a") && stack.size() == 0);
    bool started = false;
    stack.Open(std::make_unique<cSplashMenu>([&] { started = true; }));
    CHECK(stack.Press("pad_click") && started);
    stack.Open(std::make_unique<cCreditsMenu>(true));
    stack.Press("gp_okay");
    CHECK(stack.Top() && stack.Top()->Name() == "MessageMenu");
}

void Map(const std::string& folder) {
    WorldMap map;
    map.places["CBAR"].kind = PlaceKind::City;
    map.places["CBAR"].visible = true;
    map.places["WDRT"].visible = true;
    MenuGame game;
    game.map = &map;
    SaveHero hero;
    hero.location = "CBAR";
    game.heroes = {hero};
    cMenuStack stack(game, LoadFrom(folder));
    stack.Open(std::make_unique<cMapMenu>(0));
    auto* screen = dynamic_cast<cMapMenu*>(stack.Top());
    CHECK(screen && screen->Layout().Find("str_name")->text == "[CITY_CBAR_NAME]");
    CHECK(!screen->Layout().Find("butt_quest0")->visible && !screen->Layout().Find("gp_levelup")->visible);
    screen->Choose("WDRT");
    auto requests = stack.TakeRequests();
    CHECK(requests.size() == 1 && requests[0].kind == MenuRequest::Kind::Travel && requests[0].screen == "WDRT");
    screen->Choose("CBAR");
    auto* popup = dynamic_cast<cCampaignPopupMenu*>(stack.Top());
    CHECK(popup && popup->Entries().back().cancel && popup->Entries().size() >= 2);
    popup->OnCommand(static_cast<int>(popup->Entries().size()) - 1);
    CHECK(stack.Top() == screen);
    // Two quests with an action in the same place: two entries, each with its quest.
    game.quest_actions = [](int, const std::string&) {
        return std::vector<PlaceQuest>{{"QAAA", "[FIRST]"}, {"QBBB", "[SECOND]"}};
    };
    screen->Choose("CBAR");
    popup = dynamic_cast<cCampaignPopupMenu*>(stack.Top());
    const auto& entries = popup->Entries();
    const auto second = std::find_if(entries.begin(), entries.end(),
                                     [](const auto& entry) { return entry.quest == "QBBB"; });
    CHECK(second != entries.end() && second->label == "[SECOND]" && (second - 1)->quest == "QAAA");
    popup->OnCommand(static_cast<int>(second - entries.begin()));
    requests = stack.TakeRequests();
    CHECK(requests.size() == 1 && requests[0].kind == MenuRequest::Kind::QuestStep && requests[0].quest == "QBBB" &&
          requests[0].screen == "CBAR");
    stack.Press("gp_menu");
    CHECK(stack.Top()->Name() == "PauseMenu");
    stack.Press("butt_quit");
    CHECK(stack.Top()->Layout().Find("str_message")->text == "[EXITGAMECONFIRM1]");
}

struct FakeBattle : BattleControl {
    std::vector<Action> played;
    int current = 0;
    bool over = false;
    bool Over() const override { return over; }
    int Current() const override { return current; }
    int Turn() const override { return 1; }
    int Spells() const override { return 2; }
    bool CanCast(int slot) override { return slot == 1; }
    SpellInput InputOf(int) const override { return SpellInput::Row; }
    Action Suggest() override { return {}; }
    bool Play(const Action& action) override {
        played.push_back(action);
        return true;
    }
    bool items[4] = {};
    int effects = 0;
    bool HasItem(bool, int slot) const override { return items[slot]; }
    int EffectCount(bool) const override { return effects; }
};

// Above the first spell the focus goes up among the panel entries, skipping the empty cells.
void PanelFocus(const std::string& folder) {
    using Mode = cGameMenu::Mode;
    using Part = cGameMenu::Part;
    MenuGame game;
    cMenuStack stack(game, LoadFrom(folder));
    FakeBattle battle;
    stack.Open(std::make_unique<cGameMenu>(battle, [] {}));
    auto* screen = dynamic_cast<cGameMenu*>(stack.Top());
    const auto at = [&](Part part, int slot) {
        return screen->mode() == Mode::Info && screen->part() == part && screen->slot() == slot;
    };
    battle.items[0] = true;
    screen->Button(cGameMenu::Pad::HeroSpells);
    screen->Move(0, -1);
    CHECK(at(Part::Resistances, 1));
    screen->Move(0, -1);
    CHECK(at(Part::Items, 0));
    screen->Move(1, 0);  // the box next to it is empty
    CHECK(at(Part::Items, 0));
    screen->Move(0, 1);  // there is nothing below: the resistances again
    CHECK(at(Part::Resistances, 1));
    screen->Move(0, -1);
    screen->Move(0, -1);
    CHECK(at(Part::Skills, 0));  // without active effects
    battle.effects = 2;
    screen->Move(0, 1);
    CHECK(at(Part::Effects, 0));
    screen->Move(-1, 0);
    CHECK(at(Part::Effects, 1));
    screen->Move(0, 1);
    CHECK(at(Part::Items, 0));
    screen->Move(0, 1);
    screen->Move(0, 1);
    CHECK(screen->mode() == Mode::Spells && screen->slot() == 0);
    screen->Move(0, -1);
    screen->Button(cGameMenu::Pad::EnemySpells);
    CHECK(screen->mode() == Mode::Grid);
}

void BattleScreen(const std::string& folder) {
    MenuGame game;
    cMenuStack stack(game, LoadFrom(folder));
    FakeBattle battle;
    bool finished = false;
    stack.Open(std::make_unique<cGameMenu>(battle, [&] { finished = true; }));
    auto* screen = dynamic_cast<cGameMenu*>(stack.Top());
    screen->Button(cGameMenu::Pad::Confirm);
    screen->Move(1, 0);
    CHECK(battle.played.size() == 1 && battle.played[0].x1 == 5 && battle.played[0].x2 == 6);
    screen->Button(cGameMenu::Pad::HeroSpells);
    screen->Button(cGameMenu::Pad::Confirm);  // the first is not ready
    CHECK(screen->mode() == cGameMenu::Mode::Spells);
    screen->Move(0, 1);
    screen->Button(cGameMenu::Pad::Confirm);
    screen->Move(0, 2);
    battle.over = false;
    screen->Button(cGameMenu::Pad::Confirm);
    CHECK(battle.played.size() == 2 && battle.played[1].slot == 1 && battle.played[1].input0 == 6);
    screen->OnCommand(100);
    stack.Press("gp_yes");
    const auto requests = stack.TakeRequests();
    CHECK(!requests.empty() && requests.back().kind == MenuRequest::Kind::AbandonBattle && !finished);
}

void Puzzles(const std::string& folder) {
    MenuGame game;
    cMenuStack stack(game, LoadFrom(folder));
    ForgePuzzle forge(5, 1);
    int result = -1;
    stack.Open(std::make_unique<cItemGameMenu>(u"x", forge, [&](bool won) { result = won; }));
    auto* screen = dynamic_cast<cItemGameMenu*>(stack.Top());
    CHECK(screen);
    for (const char* name : {"butt_close", "butt_mini"}) {
        const auto* button = screen->Layout().Find(name);
        CHECK(!button || !button->visible);
    }
    screen->Move(1, 0);
    CHECK(screen->x() == 5 && !screen->selected());
    screen->OnCommand(100);
    stack.Press("gp_no");
    CHECK(stack.Top() == screen && result == -1);
    screen->OnCommand(100);
    stack.Press("gp_yes");
    CHECK(result == 0 && stack.size() == 0);
}

void DialogueAndDuel(const std::string& folder) {
    MenuGame game;
    game.heroes = {SaveHero{}, SaveHero{}, SaveHero{}};
    cMenuStack stack(game, LoadFrom(folder));
    XmlElement talk;
    cConversation empty;
    bool done = false;
    stack.Open(std::make_unique<cConversationMenu>(empty, true, true, cConversationMenu::ScriptCall{},
                                                   [&] { done = true; }));
    CHECK(done && stack.size() == 0);
    // A line of six rows (without character measures every paragraph is one row): two pages, letter by letter.
    XmlElement action{"Action", {{"type", "talk"}, {"text", "uno\ndue\ntre\nquattro\ncinqu\xc3\xa8\nsei"}}, "", {}};
    XmlElement actions{"Actions", {}, "", {action}};
    XmlElement root{"Conversation", {}, "", {actions}};
    cConversation speech;
    CHECK(speech.Load(XmlElement{"", {}, "", {root}}));
    done = false;
    stack.Open(std::make_unique<cConversationMenu>(speech, true, true, cConversationMenu::ScriptCall{},
                                                   [&] { done = true; }));
    auto* talking = dynamic_cast<cConversationMenu*>(stack.Top());
    CHECK(talking && talking->Visible().empty() && talking->Opening() == 0);
    talking->Advance();  // during the opening the button does nothing
    talking->Update(0.2);
    CHECK(talking->Opening() == 0.5f && talking->Entrance() == 0);
    talking->Update(0.2);
    talking->Update(0.1);
    CHECK(talking->Opening() == 1 && talking->Entrance() == 0.5f && talking->Visible().empty());
    talking->Update(0.1);
    talking->Update(0.11);  // four letters: the first row and one of the second
    CHECK(talking->Visible() == (std::vector<std::string>{"uno", "d"}));
    talking->Advance();  // completes the page
    CHECK(talking->Visible().size() == 4 && talking->Visible()[3] == "quattro" && talking->More());
    CHECK(talking->Arrow());
    talking->Update(0.6);
    CHECK(!talking->Arrow());  // blinks
    talking->Advance();
    CHECK(talking->Visible().empty() && !talking->More() && !done);
    talking->Update(1.0);  // the second page has no new entrance
    CHECK(talking->Visible() == (std::vector<std::string>{"cinqu\xc3\xa8", "sei"}) && !talking->More());
    talking->Advance();
    CHECK(done && stack.size() == 0);
    // With instant text the page appears whole as soon as the balloon is in place.
    game.instant_text = true;
    stack.Open(std::make_unique<cConversationMenu>(speech, true, true, cConversationMenu::ScriptCall{}, [] {}));
    talking = dynamic_cast<cConversationMenu*>(stack.Top());
    talking->Update(0.4);
    talking->Update(0.2);
    CHECK(talking->Visible().empty());
    talking->Update(0.01);
    CHECK(talking->Visible().size() == 4 && talking->More());
    stack.Close("ConversationMenu");
    game.instant_text = false;
    stack.Open(std::make_unique<cHeadToHeadMenu>());
    auto* duel = dynamic_cast<cHeadToHeadMenu*>(stack.Top());
    CHECK(duel && duel->HeroOf(1) == 1);
    duel->NextHero(1, -1);
    CHECK(duel->HeroOf(1) == 0);  // port: also the same hero as the first
    duel->NextHero(1, -1);
    CHECK(duel->HeroOf(1) == 2);
    // "Level Up" only with points to spend and until ready.
    CHECK(!duel->OpenLevelUp(1));
    game.heroes[2].skill_points = 4;
    duel->SetReady(1, true);
    CHECK(!duel->OpenLevelUp(1) && !duel->Layout().Find("icon_inv2")->visible);
    CHECK(duel->Layout().Find("icon_inv1")->visible);
    duel->SetReady(1, false);
    CHECK(duel->Layout().Find("icon_levelup1")->visible && duel->Layout().Find("icon_inv2")->visible);
    stack.Press("gp_done");
    const auto requests = stack.TakeRequests();
    CHECK(requests.size() == 1 && requests[0].hero == 0 && requests[0].opponent == 2);
}

}  // namespace

int main() {
    const std::string folder = "analysis/pak/Assets/Screens/ps2";
    if (!std::filesystem::exists(folder)) {
        std::printf("data not extracted: check skipped\n");
        return 0;
    }
    MainAndSinglePlayer(folder);
    OptionsAndPause(folder);
    SkillScreens(folder);
    CityScreens(folder);
    HeroAndOpponent(folder);
    CitadelChoices(folder);
    EndOfBattle(folder);
    Inventory(folder);
    Notices(folder);
    Map(folder);
    BattleScreen(folder);
    PanelFocus(folder);
    Puzzles(folder);
    DialogueAndDuel(folder);
    std::printf("screens: all good\n");
    return 0;
}
