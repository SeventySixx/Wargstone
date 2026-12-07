#include <fstream>
#include <cstdio>
#include <filesystem>

#include "ForgePuzzle.hpp"
#include "HeroSave.hpp"
#include "QuestHost.hpp"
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
    SaveHero player;
    CHECK(AcceptQuest(player, "QT00"));
    QuestHost host(player, nullptr);
    CHECK(host.Load("QT00", script));
    host.Restore(1);
    CHECK(host.State() == 1 && host.Action("CBAR") == "go" && host.Action("CDRA").empty());
    host.Execute("CBAR");
    CHECK(host.requests().size() == 1 && host.requests().front().scale && !host.requests().front().capture);
    host.CompleteAction("CBAR", false);
    CHECK(!host.completed() && host.State() == 1);
    host.CompleteAction("CBAR", true);
    CHECK(host.completed() && host.error().empty() && player.xp == 150 && player.active_quests.empty());
    CHECK(QuestDone(player, "QT00") == 1 && player.companions.size() == 1 && player.companions[0].value == 0x10001);
    std::filesystem::remove(script);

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
