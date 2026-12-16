#include <fstream>
#include <cstdio>
#include <filesystem>

#include "ForgePuzzle.hpp"
#include "HeroSave.hpp"
#include "QuestHost.hpp"
#include "CityMenu.hpp"
#include "RuneKeeper.hpp"
#include "Shop.hpp"
#include "WorldMap.hpp"
#include "Quests.hpp"
#include "RuneTable.hpp"
#include "SpellStudy.hpp"

using namespace wargstone;

#define CHECK(condition)                                                 \
    do {                                                                 \
        if (!(condition)) {                                              \
            std::printf("fallito, riga %d: %s\n", __LINE__, #condition); \
            return 1;                                                    \
        }                                                                \
    } while (0)

int main() {
    CHECK(Crc32(reinterpret_cast<const std::uint8_t*>("123456789"), 9) == 0xcbf43926u);

    // Record inventato: scrittura, rilettura, stessi byte.
    SaveHero hero;
    hero.name = u"Test";
    hero.profession = "PKNI";
    hero.level = 7;
    hero.skills = {1, 2, 3, 4, 5, 6, 7};
    hero.class_spells = {{"STHR", 1, true, true, 0}, {"SPAU", 50, false, false, 0}};
    hero.inventory = {{"IMSH", 1}, {"IBSH", 0}};
    hero.mounts = {{"MRAT", 1}, {"MWLF", 4}};
    hero.mount = 1;
    hero.companions = {{"NDKH", 0x10001}};
    const auto bytes = WriteHero(hero);
    const auto again = ParseHero(bytes);
    CHECK(again && WriteHero(*again) == bytes && again->name == u"Test");
    auto longer = bytes;
    longer.push_back(0);
    CHECK(!ParseHero(longer));
    CHECK(!ParseHero({bytes.begin(), bytes.end() - 1}));

    // File intero: scritto, riletto, stesso record.
    const auto file = BuildSaveFile({}, {hero});
    CHECK(file && file->size() == 12 + 11 * (4 + 0x40 + 0x2000));
    const std::string saved = (std::filesystem::temp_directory_path() / "wargstone_save.bin").string();
    std::ofstream(saved, std::ios::binary)
        .write(reinterpret_cast<const char*>(file->data()), static_cast<std::streamsize>(file->size()));
    const auto reread = ReadSaveRecords(saved);
    CHECK(reread && reread->size() == 1 && (*reread)[0] == bytes);
    std::filesystem::remove(saved);
    CHECK(!BuildSaveFile({}, std::vector<SaveHero>(11, hero)));

    const HeroSetup setup = again->Setup();
    CHECK(setup.mount == "MWLF" && setup.state.mount_level == 4);
    CHECK(setup.items.size() == 1 && setup.items[0] == "IMSH" && setup.companions.size() == 1);
    CHECK(setup.state.spells.size() == 1 && setup.state.learned_spells.size() == 2 && setup.state.base_life == 50);

    // Cattura: Segreta, 3 vittorie, non un boss, non già presa.
    SaveHero hunter;
    hunter.monster_record = {{"MWLF", (3u << 16) | 4u}, {"MRAT", (2u << 16) | 9u}};
    MonsterData wolf, rat;
    wolf.code = "MWLF";
    wolf.rideable = true;
    rat.code = "MRAT";
    CHECK(!hunter.CanCapture(wolf));
    hunter.buildings[0] = 1;
    CHECK(hunter.CanCapture(wolf) && !hunter.CanCapture(rat));
    hunter.AddCaptured(wolf);
    CHECK(!hunter.CanCapture(wolf) && hunter.mounts.size() == 1 && hunter.captured.empty());

    // Studio: obiettivi di SCHG (costi 6 6 6 6, score 600) e incantesimo appreso che costa la metà in più.
    Spell charge;
    charge.cost = {6, 6, 6, 6};
    charge.score = 600;
    CHECK((StudyTargetsFor(charge) == StudyTargets{133, 99, 66, 33, 10}));
    charge.cost = {0, 2, 0, 8};
    charge.score = 100;
    CHECK((StudyTargetsFor(charge) == StudyTargets{28, 42, 14, 56, 3}));
    MonsterData teacher;
    teacher.teaches = {"SCTO"};
    CHECK(hunter.Studiable({teacher}).size() == 1);
    hunter.Learn("SCTO");
    CHECK(hunter.Studiable({teacher}).empty() && hunter.class_spells.back().source == 2);
    CHECK(hunter.Progress().State().learned_spells.empty() && hunter.Progress().State().spells.size() == 1);

    // Forgia: difficoltà, punti da fare e oggetto creato.
    RuneTable runes;
    runes.Add(RuneTable::Base{'0', 1, "UDAG", 100, 1});
    runes.Add(RuneTable::Modifier{'2', 1, 1, 0, 1.25f, "UGOB", 0, 1.4f});
    runes.Add(RuneTable::Power{'0', 2, "UFIR", 100, 1});
    const auto recipe = runes.Craft("UDAG", "UGOB", "UFIR");
    CHECK(recipe && recipe->item == "J020" && recipe->difficulty == 280);
    CHECK(ForgeTarget(280) == 3 && ForgeDifficultyLabel(280) == 0 && ForgeTarget(5000) == 21);
    CHECK(ForgeDifficultyLabel(5000) == 9 && !runes.Craft("UFIR", "UGOB", "UDAG"));
    const ForgePuzzle forge(3, 7);
    int hammers = 0;
    for (int x = 0; x < 8; ++x) {
        for (int y = 1; y < 9; ++y) hammers += forge.grid().at(x, y) == Gem::Hammer;
    }
    CHECK(hammers == 3);
    hunter.AddItem("J020");
    hunter.AddItem("J020");
    CHECK(hunter.inventory.back().code == "J020" && hunter.inventory.back().value == 0);
    CHECK(hunter.inventory.size() == 1 || hunter.inventory[hunter.inventory.size() - 2].code != "J020");

    // Missioni: condizioni, registro e stato salvato.
    QuestData errand;
    errand.code = "Q1D4";
    errand.location = "CGLK";
    errand.min_level = 17;
    errand.max_level = 1000;
    errand.repeat = 1;
    errand.done_quests[0] = "Q1D3";
    SaveHero quester;
    quester.level = 16;
    CHECK(!QuestAvailable(errand, quester, "CGLK", true));
    FinishQuest(quester, "Q1D3", true);
    CHECK(QuestAvailable(errand, quester, "CGLK", true) && !QuestAvailable(errand, quester, "CGLK"));
    quester.level = 17;
    CHECK(QuestAvailable(errand, quester, "CGLK") && !QuestAvailable(errand, quester, "CBAR"));
    CHECK(AcceptQuest(quester, "Q1D4") && !QuestAvailable(errand, quester, "CGLK"));
    FinishQuest(quester, "Q1D4", false);
    CHECK(QuestTries(quester, "Q1D4") == 1 && QuestDone(quester, "Q1D4") == 0 && quester.active_quests.empty());
    FinishQuest(quester, "Q1D4", true);
    CHECK(QuestTries(quester, "Q1D4") == 2 && !QuestAvailable(errand, quester, "CGLK"));
    CHECK(WriteQuestState(quester, {1, 300, 0}));
    CHECK((ReadQuestState(quester, 3) == std::vector<std::int32_t>{1, 300, 0}) && quester.quest_state[1] == 0xff);

    // Script di una missione: eventi, richieste, stato e conclusione.
    const std::string script = (std::filesystem::temp_directory_path() / "wargstone_quest.lua").string();
    std::ofstream(script) << "local s = 0\n"
                             "local function OnLoad() s = QUEST_LOAD_INT() end\n"
                             "local function OnSave() QUEST_SAVE_INT(s) end\n"
                             "local function OnQueryAction(at) if at == 'CBAR' then return 'go' end return '' end\n"
                             "local function OnExecuteAction(at) QUEST_BATTLE_NOCAPTURE('QT00', 0, 1) end\n"
                             "local function OnCompleteAction(at, won) if won == 1 then s = 2; QUEST_REWARD_XP(150);"
                             " QUEST_ADD_COMPANION('NDRO'); QUEST_COMPLETE('QT00') end end\n"
                             "QT00 = {OnLoad = OnLoad, OnSave = OnSave, OnQueryAction = OnQueryAction,"
                             " OnExecuteAction = OnExecuteAction, OnCompleteAction = OnCompleteAction}\n";
    // Un oggetto indossato che raddoppia l'esperienza, e le soglie di livello.
    const std::filesystem::path scripts = std::filesystem::temp_directory_path() / "wargstone_scripts";
    std::filesystem::create_directories(scripts / "Items");
    std::ofstream(scripts / "Items" / "IT00.lua")
        << "IT00 = {OnReceiveXP = function(value) if IS_GAME_OVER() then return value * 2 end return value end}\n";
    QuestContext rewards;
    rewards.script_dir = scripts.string();
    rewards.profession = ProfessionData{};
    rewards.profession->xp[2] = 100;
    rewards.profession->xp[3] = 200;
    rewards.profession->xp[4] = 400;
    SaveHero player;
    player.inventory = {{"IT00", 1}};
    CHECK(AcceptQuest(player, "QT00"));
    QuestHost host(player, rewards);
    CHECK(host.Load("QT00", script));
    host.Restore(1);
    CHECK(host.State() == std::vector<int>{1} && host.Action("CBAR") == "go" && host.Action("CDRA").empty());
    host.Execute("CBAR");
    CHECK(host.requests().size() == 1 && host.requests().front().scale && !host.requests().front().capture);
    host.CompleteAction("CBAR", false);
    CHECK(!host.completed() && host.State() == std::vector<int>{1});
    host.CompleteAction("CBAR", true);
    CHECK(host.completed() && host.error().empty() && player.xp == 300 && player.active_quests.empty());
    CHECK(host.reward_xp() == 150 && host.levels_gained() == 2 && player.level == 3 && player.skill_points == 8);
    CHECK(QuestDone(player, "QT00") == 1 && player.companions.size() == 1 && player.companions[0].value == 0x10001);
    std::filesystem::remove(script);
    std::filesystem::remove_all(scripts);

    // Rovine: l'indice registrato è quello del gestore; le concluse sono al massimo tre.
    SaveHero world;
    AddRuin(world, "RWHV");
    AddRuin(world, "RWHV");
    CHECK(world.ruins.size() == 1 && RuinCount(world, "RWHV") == 2 && world.ruins[0][4] == 14);
    FinishRuin(world, "RWHV");
    CHECK(RuinCount(world, "RWHV") == 1 && world.more_ruins.empty());
    FinishRuin(world, "RWHV");
    for (const char* ruin : {"RWGS", "RTLH", "RWRO"}) {
        AddRuin(world, ruin);
        FinishRuin(world, ruin);
    }
    CHECK(world.ruins.empty() && world.more_ruins.size() == 3 && world.more_ruins[0][0] == 'R' &&
          world.more_ruins[0][2] == 'G' && world.more_ruins[0][16] == 1);

    SetCityStatus(world, "CBAR", 3);
    CHECK(world.places.empty());  // lo stato si scrive solo su un luogo già presente
    SetVisible(world, "CBAR", true);
    SetCityStatus(world, "CBAR", 3);
    CHECK(IsVisible(world, "CBAR") && world.places[0][6] == 3);

    const EncounterTable roads{{"EAHG", {"CHTP", "WPAR"}}};
    AddEncounter(world, "EAHG");
    AddEncounter(world, "EAHG");
    CHECK(world.encounters.size() == 1 && EncounterAt(world, roads, "WPAR", "CHTP") == "EAHG" &&
          EncounterAt(world, roads, "WPAR", "CBAR").empty());
    RemoveEncounter(world, "EAHG");
    CHECK(world.encounters.empty());

    // QUEST_COMPLETE_PART: OnCompleteAction arriva dopo; con due soli argomenti non succede nulla.
    const std::string part_script = (std::filesystem::temp_directory_path() / "wargstone_part.lua").string();
    std::ofstream(part_script) << "local seen = ''\n"
                                  "local function OnEnterLocation(l) QUEST_COMPLETE_PART('QT01', l, 1) end\n"
                                  "local function OnExecuteAction(l) QUEST_COMPLETE_PART('QT01', 1) end\n"
                                  "local function OnCompleteAction(l, s) seen = l .. s end\n"
                                  "local function OnQueryProgress() return seen end\n"
                                  "QT01 = {OnEnterLocation = OnEnterLocation, OnExecuteAction = OnExecuteAction,\n"
                                  "  OnCompleteAction = OnCompleteAction, OnQueryProgress = OnQueryProgress}\n";
    QuestHost parts(world, QuestContext{});
    CHECK(parts.Load("QT01", part_script));
    parts.Execute("CBAR");
    CHECK(!parts.ResumePart());
    parts.EnterLocation("CBAR");
    CHECK(parts.ProgressText().empty() && parts.ResumePart() && parts.ProgressText() == "CBAR1");
    CHECK(!parts.ResumePart() && parts.error().empty());
    std::filesystem::remove(part_script);

    // Negozio: la merce segue il seme, i posseduti non compaiono, si vende a un quarto.
    ItemTable wares;
    for (int i = 0; i < 40; ++i) wares.push_back({"I" + std::to_string(100 + i), i / 10, 100 + i, 1 + i % 3, 0, 0, 0});
    SaveHero buyer;
    buyer.name = u"M";
    buyer.battles = 7;
    buyer.gold = 1000;
    const auto stock = ShopStock(buyer, wares);
    CHECK(stock.size() == 24 && stock[0].heading && stock[0].location == 0 && !stock[1].heading);
    for (std::size_t i = 1; i < stock.size(); ++i) {
        CHECK(stock[i - 1].location < stock[i].location || stock[i].heading || stock[i - 1].price <= stock[i].price);
    }
    CHECK(Buy(buyer, stock[1], wares) && buyer.gold == 1000 - stock[1].price);
    CHECK(buyer.inventory.size() == 1 && buyer.inventory[0].value == 1);  // posizione libera: subito indossato
    CHECK(!Buy(buyer, stock[1], wares) && ShopStock(buyer, wares).size() < stock.size() && ShopSales(buyer, wares).empty());
    CHECK(Buy(buyer, stock[2], wares) && buyer.inventory[1].value == 0);
    const auto sales = ShopSales(buyer, wares);
    const int gold = buyer.gold;
    CHECK(sales.size() == 2 && sales[1].price == stock[2].price / 4 && Sell(buyer, sales[1]));
    CHECK(buyer.gold == gold + stock[2].price / 4 && buyer.inventory.size() == 1);

    // Compagni: congedo, ritorno solo a casa sua, limite di usi e gruppo di 8.
    const CompanionData drong{"NDRO", "WDRT", 0}, brief{"NSER", "CBAR", 2};
    SaveHero band;
    AddCompanion(band, "NDRO");
    CHECK(StatusOf(band, drong) == CompanionStatus::InParty && band.Setup().companions.size() == 1);
    CHECK(DismissCompanion(band, drong) && !DismissCompanion(band, drong));
    CHECK(band.companions[0].value == 2 && band.Setup().companions.empty() && HasCompanion(band, "NDRO"));
    CHECK(StatusOf(band, drong) == CompanionStatus::Away && !RejoinCompanion(band, drong));
    band.location = "WDRT";
    CHECK(StatusOf(band, drong) == CompanionStatus::CanRejoin && RejoinCompanion(band, drong));
    CHECK(band.companions[0].value == 0x10002 && CompanionSelected(band, "NDRO"));
    AddCompanion(band, "NSER");
    CHECK(DismissCompanion(band, brief) && !HasCompanion(band, "NSER"));  // due usi: se ne va per sempre
    CHECK(DismissCompanion(band, drong));
    for (int i = 0; i < 8; ++i) AddCompanion(band, "N00" + std::to_string(i));
    CHECK(StatusOf(band, drong) == CompanionStatus::PartyFull && !RejoinCompanion(band, drong));

    // Mappa: percorso più corto fra luoghi visibili, giorni, rendite e un viaggio con incontro perso.
    WorldMap atlas;
    atlas.places["CA00"] = {PlaceKind::City, 0, 0, true, 0, 100};
    atlas.places["W001"] = {PlaceKind::Waypoint, 100, 0, true, 0, 0};
    atlas.places["W002"] = {PlaceKind::Waypoint, 100, 90, true, 0, 0};
    atlas.places["CB00"] = {PlaceKind::City, 200, 0, true, 10, 0};
    atlas.roads = {{"CA00", "W002"}, {"W002", "CB00"}, {"CA00", "W001"}, {"CB00", "W001"}};
    SaveHero walker;
    walker.location = "CA00";
    walker.level = 10;
    CHECK((FindPath(walker, atlas, "CA00", "CB00") == std::vector<std::string>{"W001", "CB00"}));
    SetVisible(walker, "W001", false);
    CHECK((FindPath(walker, atlas, "CA00", "CB00") == std::vector<std::string>{"W002", "CB00"}));
    walker.places.clear();
    CHECK(RoadDays(atlas, "CA00", "W001") == 2 && TravelDays(2, false, 0) == 2 && TravelDays(2, true, 0) == 3 &&
          TravelDays(2, true, 2) == 1 && TravelDays(1, true, 2) == 1);
    cDice calendar(7);
    walker.places.push_back({'C', 'A', '0', '0', 1, 0, 0, 1, 0, 0, 0, 0});
    walker.buildings[7] = 1;
    walker.date = 29;
    AdvanceDays(walker, atlas, 1, calendar);
    CHECK(walker.date == 30 && (walker.places[0][8] == 150 || walker.places[0][5] == 1));

    const std::filesystem::path lanes = std::filesystem::temp_directory_path() / "wargstone_roads";
    std::filesystem::create_directories(lanes / "Encounters");
    std::ofstream(lanes / "Encounters" / "ET00.lua")
        << "ET00 = {OnExecute = function() QUEST_ENCOUNTER_BATTLE('ET00', 'MGOB', 1) end,"
           " OnComplete = function(won) if won == 1 then QUEST_ENCOUNTER_REMOVE('ET00') QUEST_ENCOUNTER_CONTINUE()"
           " else QUEST_ENCOUNTER_TURNBACK() end end}\n";
    QuestContext travel;
    travel.script_dir = lanes.string();
    travel.encounters = {{"ET00", {"CA00", "W001"}}};
    SaveHero traveller;
    traveller.location = "CA00";
    traveller.level = 5;
    AddEncounter(traveller, "ET00");
    QuestHost road(traveller, travel);
    CHECK(!Journey(road, atlas, "CB00", 0).valid());  // la città chiede il livello 10
    Journey lost(road, atlas, "W001", 0);
    CHECK(lost.Next().event == Journey::Event::Encounter && road.encounter_monster() == "MGOB");
    lost.Resolve(false);
    const Journey::Step back = lost.Next();
    CHECK(back.event == Journey::Event::Reached && back.place == "CA00" && back.days == 0 && traveller.date == 0);
    CHECK(lost.Next().event == Journey::Event::Done && traveller.encounters.size() == 1);
    Journey won(road, atlas, "W001", 0);
    CHECK(won.Next().event == Journey::Event::Encounter);
    won.Resolve(true);
    CHECK(won.Next().days == 2 && traveller.location == "W001" && traveller.encounters.empty() && road.error().empty());
    std::filesystem::remove_all(lanes);

    // Assedio: edificio 4 per una città nuova, sempre per una in rivolta, mai se chiusa.
    SaveHero besieger;
    CHECK(!CanSiege(besieger, atlas, "CA00") && !CanSiege(besieger, atlas, "W001"));
    besieger.buildings[4] = 1;
    CHECK(CanSiege(besieger, atlas, "CA00"));
    ResolveSiege(besieger, "CA00", true);
    CHECK(!CanSiege(besieger, atlas, "CA00") && besieger.places[0][4] == 1 && besieger.places[0][7] == 1);
    besieger.places[0][5] = 1;
    besieger.buildings[4] = 0;
    CHECK(CanSiege(besieger, atlas, "CA00"));
    ResolveSiege(besieger, "CA00", false);
    CHECK(besieger.places[0][4] == 0 && besieger.places[0][5] == 1);
    besieger.places[0][6] = 3;
    CHECK(!CanSiege(besieger, atlas, "CA00"));

    // Mostro di missione: la crescita si conta dal livello base, le modifiche restano.
    MonsterData grunt;
    grunt.base_level = 5;
    grunt.level_to = 20;
    grunt.life = 30;
    grunt.life_add = 2.0f;
    Combatant tuned = MakeMonster(grunt, 5);
    tuned.level -= 2;
    tuned.max_life -= 20;
    GrowMonster(tuned, grunt, 10);
    CHECK(tuned.level == 8 && tuned.max_life == 20);

    // Menu del luogo e Taverna.
    const std::vector<Rumor> gossip{{"U1", "CA00", false, 5, Rumor::Condition::None, ""},
                                    {"U2", "", true, 0, Rumor::Condition::Rumor, "U1"},
                                    {"U3", "CA00", false, 0, Rumor::Condition::Level, "99"}};
    SaveHero patron;
    patron.level = 5;
    patron.gold = 4;
    using enum PlaceAction;
    CHECK((PlaceActions(patron, atlas, gossip, {}, "CA00", true) ==
           std::vector<PlaceAction>{GetQuests, Tavern, Shop, Inventory, QuestStep}));
    CHECK(RumorsAt(patron, gossip, atlas, "CA00").size() == 1 && !HearRumor(patron, gossip[0]));
    patron.gold = 5;
    CHECK(HearRumor(patron, gossip[0]) && patron.gold == 0 && HearRumor(patron, gossip[1]));
    CHECK(patron.rumors[0].code == "U2" && patron.rumors[1].code == "U1" && RumorsAt(patron, gossip, atlas, "CA00").empty());
    ResolveSiege(patron, "CA00", true);
    patron.places[0][5] = 1;  // in rivolta: solo l'assedio e l'inventario
    CHECK((PlaceActions(patron, atlas, gossip, {}, "CA00", true) == std::vector<PlaceAction>{Siege, Inventory}));
    patron.places[0][5] = 0;
    patron.places[0][6] = 4;
    CHECK((PlaceActions(patron, atlas, gossip, {}, "CA00", false) == std::vector<PlaceAction>{Citadel, GetQuests, Inventory}));

    // Custodi delle rune: serve la Forgia, e la runa non si cerca due volte.
    const std::vector<RuneSite> sites{{"UEAR", "MZOM", "WSKE", 14}};
    SaveHero seeker;
    CHECK(!RuneToSeek(seeker, sites, "WSKE"));
    seeker.buildings[3] = 1;
    CHECK(RuneToSeek(seeker, sites, "WSKE") == &sites[0] && !RuneToSeek(seeker, sites, "WAPS"));
    CHECK(WinRune(seeker, "UEAR") && !WinRune(seeker, "UEAR") && seeker.runes.size() == 1);
    CHECK(!RuneToSeek(seeker, sites, "WSKE"));

    // Salvataggio vero (non versionato): ogni record si rilegge e si riscrive identico.
    const char* path = "analysis/save/pq/BESLES-54995/BESLES-54995";
    if (std::filesystem::exists(path)) {
        const auto records = ReadSaveRecords(path);
        CHECK(records && !records->empty());
        for (const auto& record : *records) {
            const auto real = ParseHero(record);
            CHECK(real && WriteHero(*real) == record);
        }
    }
    return 0;
}
