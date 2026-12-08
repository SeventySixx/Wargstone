#include "CityMenu.hpp"

#include <algorithm>
#include <cstdlib>
#include <filesystem>

#include "BinaryXml.hpp"
#include "QuestWorld.hpp"
#include "Quests.hpp"

namespace wargstone {

namespace {

SaveBytes<12> PlaceEntry(const SaveHero& hero, const std::string& code) {
    for (const SaveBytes<12>& entry : hero.places) {
        if (std::string(entry.begin(), entry.begin() + 4) == code) return entry;
    }
    return {};
}

bool Heard(const SaveHero& hero, const std::string& code) {
    return std::any_of(hero.rumors.begin(), hero.rumors.end(),
                       [&](const SaveEntry& entry) { return entry.code == code; });
}

bool Met(const SaveHero& hero, const Rumor& rumor) {
    switch (rumor.condition) {
        case Rumor::Condition::None: return true;
        case Rumor::Condition::Rumor: return Heard(hero, rumor.data);
        case Rumor::Condition::Quest: return QuestDone(hero, rumor.data) > 0;
        case Rumor::Condition::Level: return hero.level >= std::atoi(rumor.data.c_str());
        case Rumor::Condition::Gold: return hero.gold >= std::atoi(rumor.data.c_str());
        case Rumor::Condition::Item: return HasItem(hero, rumor.data);
    }
    return false;
}

}  // namespace

std::vector<Rumor> LoadRumors(const std::string& directory) {
    std::vector<Rumor> rumors;
    std::error_code error;
    for (const auto& file : std::filesystem::directory_iterator(directory, error)) {
        if (file.path().extension() != ".xml") continue;
        const auto document = LoadBinaryXml(file.path().string());
        const XmlElement* root = document ? document->Child("Rumor") : nullptr;
        const XmlElement* data = root ? root->Child("Data") : nullptr;
        const XmlElement* condition = root ? root->Child("Condition") : nullptr;
        if (!data || !condition) continue;
        const std::string type = condition->Attribute("type");
        Rumor rumor{root->Attribute("id"), data->Attribute("city"), data->Attribute("sticky") == "yes",
                    std::atoi(data->Attribute("cost").c_str()), Rumor::Condition::None, condition->Attribute("data")};
        if (type == "rumor") rumor.condition = Rumor::Condition::Rumor;
        if (type == "quest") rumor.condition = Rumor::Condition::Quest;
        if (type == "level") rumor.condition = Rumor::Condition::Level;
        if (type == "gold") rumor.condition = Rumor::Condition::Gold;
        if (type == "item") rumor.condition = Rumor::Condition::Item;
        rumors.push_back(rumor);
    }
    std::sort(rumors.begin(), rumors.end(), [](const Rumor& a, const Rumor& b) { return a.code < b.code; });
    return rumors;
}

std::vector<const Rumor*> RumorsAt(const SaveHero& hero, const std::vector<Rumor>& rumors, const WorldMap& map,
                                   const std::string& place) {
    std::vector<const Rumor*> found;
    const auto city = map.places.find(place);
    if (city != map.places.end() && city->second.kind == PlaceKind::City &&
        (PlaceEntry(hero, place)[5] || hero.level < city->second.level)) {
        return found;
    }
    for (const Rumor& rumor : rumors) {
        if ((rumor.city.empty() || rumor.city == place) && !Heard(hero, rumor.code) && Met(hero, rumor)) {
            found.push_back(&rumor);
        }
    }
    return found;
}

bool HearRumor(SaveHero& hero, const Rumor& rumor) {
    if (hero.gold < rumor.cost || Heard(hero, rumor.code)) return false;
    hero.gold -= rumor.cost;
    std::size_t at = 0;
    while (!rumor.sticky && at < hero.rumors.size() && (hero.rumors[at].value & 0xff)) ++at;
    hero.rumors.insert(hero.rumors.begin() + static_cast<std::ptrdiff_t>(std::min<std::size_t>(at, 3)),
                       {rumor.code, rumor.sticky ? 1u : 0u});
    return true;
}

std::vector<PlaceAction> PlaceActions(const SaveHero& hero, const WorldMap& map, const std::vector<Rumor>& rumors,
                                      const std::vector<RuneSite>& runes, const std::string& place, bool quest_step) {
    std::vector<PlaceAction> actions;
    bool revolt = false;
    const auto found = map.places.find(place);
    if (found != map.places.end() && found->second.kind == PlaceKind::City) {
        const SaveBytes<12> entry = PlaceEntry(hero, place);
        const int status = entry[6];  // CITYSTATUS_*: 2 solo assedio, 3 chiusa, 4 chiusa con missioni
        revolt = entry[5] && status != 3 && status != 4;
        if (!revolt && entry[4]) actions.push_back(PlaceAction::Citadel);
        else if (CanSiege(hero, map, place)) actions.push_back(PlaceAction::Siege);
        if (!revolt && status != 2 && status != 3) {
            actions.push_back(PlaceAction::GetQuests);
            if (status != 4) {
                if (!RumorsAt(hero, rumors, map, place).empty()) actions.push_back(PlaceAction::Tavern);
                actions.push_back(PlaceAction::Shop);
            }
        }
    }
    actions.push_back(PlaceAction::Inventory);
    if (quest_step && !revolt) actions.push_back(PlaceAction::QuestStep);
    if (RuneToSeek(hero, runes, place)) actions.push_back(PlaceAction::SeekRune);
    return actions;
}

}  // namespace wargstone
