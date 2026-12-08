// Prova la mappa con l'eroe salvato: `play_map [DESTINAZIONE [PARTENZA]] [--lose] [--seed N]`.
// Senza destinazione elenca i luoghi raggiungibili. Gli incontri si vincono (con --lose si perdono).
// Il salvataggio non viene riscritto.
#include <cstdio>
#include <cstdlib>
#include <string>
#include <vector>

#include "CityMenu.hpp"
#include "QuestWorld.hpp"
#include "TextLibrary.hpp"
#include "WorldMap.hpp"

using namespace wargstone;

int main(int argc, char** argv) {
    std::vector<std::string> places;
    std::string menu_at;
    bool lose = false;
    unsigned seed = 1;
    for (int a = 1; a < argc; ++a) {
        const std::string option = argv[a];
        if (option == "--lose") lose = true;
        else if (option == "--at" && a + 1 < argc) menu_at = argv[++a];  // il menu di un luogo
        else if (option == "--seed" && a + 1 < argc) seed = static_cast<unsigned>(std::atoi(argv[++a]));
        else places.push_back(option);
    }
    const auto records = ReadSaveRecords("analysis/save/pq/BESLES-54995/BESLES-54995");
    auto hero = records && !records->empty() ? ParseHero(records->front()) : std::nullopt;
    const WorldMap map = LoadWorldMap("analysis/pak/Assets");
    if (!hero || map.places.empty()) {
        std::printf("salvataggio o mappa non letti\n");
        return 2;
    }
    TextLibrary texts;
    for (const char* file : {"StandardSitesText", "StandardMonstersText"}) {
        texts.Load(std::string("analysis/pak/Italian/") + file + ".xml");
    }
    const auto name = [&](const std::string& code) {
        for (const char* kind : {"CITY_", "WAYPOINT_", "RUIN_"}) {
            const std::string tag = "[" + std::string(kind) + code + "_NAME]";
            const std::string text = texts.Get(tag);
            if (!text.empty() && text != tag) return text + " (" + code + ")";
        }
        return code;
    };
    if (places.size() > 1) hero->location = places[1];

    QuestContext context;
    context.texts = &texts;
    context.script_dir = "analysis/lua_src/Assets";
    context.encounters = LoadEncounters("analysis/pak/Assets/Encounters");
    context.seed = seed;
    QuestHost host(*hero, context);
    int speed = 0;
    if (hero->mount >= 0 && hero->mount < static_cast<int>(hero->mounts.size())) {
        const auto mount = LoadMonsterData("analysis/pak/Assets/Monsters/" + hero->mounts[hero->mount].code + ".xml");
        if (mount) speed = mount->mount.speed;
    }
    std::printf("eroe a %s, livello %d, giorno %d, velocità della cavalcatura %d\n", name(hero->location).c_str(),
                hero->level, hero->date, speed);
    if (!menu_at.empty()) {
        for (const char* file : {"StandardRumorsText"}) texts.Load(std::string("analysis/pak/Italian/") + file + ".xml");
        const auto rumors = LoadRumors("analysis/pak/Assets/Rumors");
        const auto runes = LoadRuneSites("analysis/pak/Assets/Runes/Runes.xml");
        const char* labels[] = {"La tua Cittadella", "Assedio!", "Ottieni missioni", "Taverna", "Bottega", "Inventario eroe",
                                "Missione", "Cerca le Rune"};
        std::printf("menu di %s (senza le azioni delle missioni in corso):\n", name(menu_at).c_str());
        for (const PlaceAction action : PlaceActions(*hero, map, rumors, runes, menu_at, false)) {
            std::printf("  %s\n", labels[static_cast<int>(action)]);
        }
        for (const Rumor* rumor : RumorsAt(*hero, rumors, map, menu_at)) {
            std::printf("  voce %s: %s, %d oro\n", rumor->code.c_str(),
                        texts.Get("[RUMOR_" + rumor->code + "_NAME]").c_str(), rumor->cost);
        }
        return 0;
    }
    if (places.empty()) {
        for (const auto& [code, place] : map.places) {
            Journey journey(host, map, code, speed);
            if (journey.valid()) std::printf("  %s: %zu tratte\n", name(code).c_str(), journey.path().size());
        }
        return 0;
    }
    Journey journey(host, map, places[0], speed);
    if (!journey.valid()) {
        std::printf("non si può andare a %s\n", name(places[0]).c_str());
        return 1;
    }
    std::printf("percorso:");
    for (const std::string& step : journey.path()) std::printf(" -> %s", name(step).c_str());
    std::printf("\n");
    for (;;) {
        const Journey::Step step = journey.Next();
        if (step.event == Journey::Event::Done) break;
        if (step.event == Journey::Event::Encounter) {
            std::printf("  incontro %s: %s, %s\n", step.encounter.c_str(),
                        texts.Get("[MONSTER_" + host.encounter_monster() + "_NAME]").c_str(), lose ? "persa" : "vinta");
            journey.Resolve(!lose);
            continue;
        }
        std::printf("  arrivo a %s: +%d giorni (giorno %d)", name(step.place).c_str(), step.days, hero->date);
        if (step.income) std::printf(", rendita %d oro", step.income);
        if (!step.revolt.empty()) std::printf(", si ribella %s", name(step.revolt).c_str());
        std::printf("\n");
    }
    std::printf("incontri attivi sulla mappa: %zu\n", hero->encounters.size());
    if (!host.error().empty()) std::printf("errore di script: %s\n", host.error().c_str());
    return host.error().empty() ? 0 : 1;
}
