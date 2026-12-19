// The saved hero's quests: those in progress and those offered by every city or place.
//   list_quests [PLACE]
#include <algorithm>
#include <cstdio>
#include <cstdlib>
#include <filesystem>
#include <map>
#include <string>

#include "HeroSave.hpp"
#include "Quests.hpp"
#include "TextLibrary.hpp"

using namespace wargstone;

int main(int argc, char** argv) {
    namespace fs = std::filesystem;
    // With WARGSTONE_SAVE another save is read (for example the port's).
    const char* save = std::getenv("WARGSTONE_SAVE");
    const auto records = ReadSaveRecords(save ? save : "analysis/save/pq/BESLES-54995/BESLES-54995");
    const auto hero = records && !records->empty() ? ParseHero((*records)[std::getenv("WARGSTONE_HERO") ? std::min<std::size_t>(std::atoi(std::getenv("WARGSTONE_HERO")), records->size() - 1) : 0]) : std::nullopt;
    if (!hero || !fs::exists("analysis/pak/Assets/Quests")) {
        std::printf("save or data not found: run from the project root\n");
        return 2;
    }
    TextLibrary texts;
    for (const char* name : {"StandardQuestsText", "StandardSitesText"}) {
        texts.Load(std::string("analysis/pak/Italian/") + name + ".xml");
    }
    std::map<std::string, QuestData> quests;
    for (const auto& file : fs::directory_iterator("analysis/pak/Assets/Quests")) {
        if (file.path().extension() != ".xml") continue;
        if (const auto quest = LoadQuestData(file.path().string())) quests[quest->code] = *quest;
    }
    const auto place = [&](const std::string& code) {
        const std::string tag = (code.rfind('C', 0) == 0 ? "[CITY_" : "[WAYPOINT_") + code + "_NAME]";
        return code.empty() ? std::string("(ovunque)") : texts.Get(tag) + " (" + code + ")";
    };
    std::printf("level %d, quests completed %zu of %zu, in progress %zu\n", hero->level, hero->quests.size(),
                quests.size(), hero->active_quests.size());
    const auto state = ReadQuestState(*hero, hero->active_quests.size());
    for (std::size_t i = 0; i < hero->active_quests.size(); ++i) {
        const std::string code(reinterpret_cast<const char*>(hero->active_quests[i].data()), 4);
        std::printf("  in progress: %s «%s», state %d\n", code.c_str(), texts.Get(quests[code].name_tag).c_str(),
                    i < state.size() ? state[i] : -1);
    }
    std::map<std::string, std::string> offers;
    for (const auto& [code, quest] : quests) {
        const std::string where = argc > 1 ? argv[1] : quest.location;
        if (!QuestAvailable(quest, *hero, where, true)) continue;
        std::string line = "    " + code + " «" + texts.Get(quest.name_tag) + "»";
        if (hero->level < quest.min_level) line += "  (needs level " + std::to_string(quest.min_level) + ")";
        if (QuestDone(*hero, code) > 0) line += "  (already done)";
        offers[where] += line + "\n";
    }
    for (const auto& [where, lines] : offers) std::printf("%s\n%s", place(where).c_str(), lines.c_str());
    return 0;
}
