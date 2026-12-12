#include "QuestWorld.hpp"

#include <algorithm>
#include <cstdlib>
#include <cstring>
#include <filesystem>

#include "BinaryXml.hpp"

namespace wargstone {

namespace {

constexpr int kPartySize = 8;
constexpr std::size_t kDoneRuins = 3;
// L'ordine delle rovine nel gestore (cRuinManager), che il salvataggio registra. [Verificato] in memoria su PCSX2.
constexpr const char* kRuins[] = {"RDST", "RBST", "RATO", "RICM", "RVOL", "RDSH", "RCBL", "RHAG", "RUML", "RDGV",
                                  "RMOL", "RSCV", "RSCC", "RTLH", "RWHV", "RTHC", "RWCV", "ROTO", "RSTR", "RWRO",
                                  "ROOU", "RGSE", "RDPS", "RWGS", "REGB", "RSLV", "RDCV", "RSKM"};

template <std::size_t N>
std::string CodeAt(const SaveBytes<N>& entry) {
    const char* text = reinterpret_cast<const char*>(entry.data());
    return std::string(text, strnlen(text, 4));
}

template <std::size_t N>
auto Find(std::vector<SaveBytes<N>>& list, const std::string& code) {
    return std::find_if(list.begin(), list.end(), [&](const SaveBytes<N>& entry) { return CodeAt(entry) == code; });
}

std::int32_t Word(const SaveBytes<20>& entry, std::size_t at) {
    std::int32_t value = 0;
    std::memcpy(&value, entry.data() + at, 4);
    return value;
}

void SetWord(SaveBytes<20>& entry, std::size_t at, std::int32_t value) { std::memcpy(entry.data() + at, &value, 4); }

// La voce del luogo, creata se manca (0x0018c1c0).
SaveBytes<12>& Place(SaveHero& hero, const std::string& code) {
    auto entry = Find(hero.places, code);
    if (entry != hero.places.end()) return *entry;
    SaveBytes<12> added{};
    std::memcpy(added.data(), code.data(), std::min<std::size_t>(code.size(), 4));
    hero.places.push_back(added);
    return hero.places.back();
}

}  // namespace

EncounterTable LoadEncounters(const std::string& directory) {
    EncounterTable table;
    std::error_code error;
    for (const auto& file : std::filesystem::directory_iterator(directory, error)) {
        if (file.path().extension() != ".xml") continue;
        const auto document = LoadBinaryXml(file.path().string());
        const XmlElement* root = document ? document->Child("Encounter") : nullptr;
        const XmlElement* location = root ? root->Child("Location") : nullptr;
        if (location) table[root->Attribute("id")] = {location->Attribute("start"), location->Attribute("end")};
    }
    return table;
}

void SetVisible(SaveHero& hero, const std::string& place, bool visible) { Place(hero, place)[7] = visible; }

bool IsVisible(const SaveHero& hero, const std::string& place) {
    for (const SaveBytes<12>& entry : hero.places) {
        if (CodeAt(entry) == place) return entry[7] != 0;
    }
    return RuinCount(hero, place) > 0;
}

void SetCityStatus(SaveHero& hero, const std::string& city, int status) {
    const auto entry = Find(hero.places, city);
    if (entry != hero.places.end()) (*entry)[6] = static_cast<std::uint8_t>(status);
}

void AddRuin(SaveHero& hero, const std::string& code) {
    const auto done = Find(hero.more_ruins, code);
    if (done != hero.more_ruins.end()) hero.more_ruins.erase(done);
    const auto open = Find(hero.ruins, code);
    if (open != hero.ruins.end()) {
        SetWord(*open, 8, Word(*open, 8) + 1);
        return;
    }
    const auto known = std::find(std::begin(kRuins), std::end(kRuins), code);
    if (known == std::end(kRuins)) return;
    SaveBytes<20> entry{};
    std::memcpy(entry.data(), code.data(), 4);
    SetWord(entry, 4, static_cast<std::int32_t>(known - std::begin(kRuins)));
    SetWord(entry, 8, 1);
    SetWord(entry, 12, -1);
    hero.ruins.push_back(entry);
}

void FinishRuin(SaveHero& hero, const std::string& code) {
    const auto open = Find(hero.ruins, code);
    if (open == hero.ruins.end()) return;
    SetWord(*open, 8, Word(*open, 8) - 1);
    if (Word(*open, 8) > 0) return;
    SaveBytes<20> entry = *open;
    entry[16] = 1;
    hero.ruins.erase(open);
    if (hero.more_ruins.size() >= kDoneRuins) hero.more_ruins.erase(hero.more_ruins.begin());
    hero.more_ruins.push_back(entry);
}

int RuinCount(const SaveHero& hero, const std::string& code) {
    for (const SaveBytes<20>& entry : hero.ruins) {
        if (CodeAt(entry) == code) return Word(entry, 8);
    }
    return 0;
}

void AddEncounter(SaveHero& hero, const std::string& code) {
    if (std::find(hero.encounters.begin(), hero.encounters.end(), code) == hero.encounters.end()) {
        hero.encounters.push_back(code);
    }
}

std::string EncounterAt(const SaveHero& hero, const EncounterTable& table, const std::string& a, const std::string& b) {
    for (const std::string& code : hero.encounters) {
        const auto found = table.find(code);
        if (found == table.end()) continue;
        const Encounter& road = found->second;
        if ((road.start == a && road.end == b) || (road.start == b && road.end == a)) return code;
    }
    return "";
}

void RemoveEncounter(SaveHero& hero, const std::string& code) {
    const auto found = std::find(hero.encounters.begin(), hero.encounters.end(), code);
    if (found != hero.encounters.end()) hero.encounters.erase(found);
}

bool HasItem(const SaveHero& hero, const std::string& code) {
    return std::any_of(hero.inventory.begin(), hero.inventory.end(),
                       [&](const SaveEntry& item) { return item.code == code; });
}

void RemoveItem(SaveHero& hero, const std::string& code) {
    const auto found = std::find_if(hero.inventory.begin(), hero.inventory.end(),
                                    [&](const SaveEntry& item) { return item.code == code; });
    if (found != hero.inventory.end()) hero.inventory.erase(found);
}

bool HasAward(const SaveHero& hero, const std::string& code) {
    return std::find(hero.awards.begin(), hero.awards.end(), code) != hero.awards.end();
}

bool HasCompanion(const SaveHero& hero, const std::string& code) {
    return std::any_of(hero.companions.begin(), hero.companions.end(),
                       [&](const SaveEntry& entry) { return entry.code == code; });
}

bool CompanionSelected(const SaveHero& hero, const std::string& code) {
    return std::any_of(hero.companions.begin(), hero.companions.end(), [&](const SaveEntry& entry) {
        return entry.code == code && ((entry.value >> 16) & 0xff) != 0;
    });
}

namespace {

int PartySize(const SaveHero& hero) {
    return static_cast<int>(std::count_if(hero.companions.begin(), hero.companions.end(), [](const SaveEntry& entry) {
        return ((entry.value >> 16) & 0xff) != 0;
    }));
}

}  // namespace

void AddCompanion(SaveHero& hero, const std::string& code) {
    if (HasCompanion(hero, code)) return;
    hero.companions.push_back({code, PartySize(hero) < kPartySize ? 0x10001u : 0u});
}

void RemoveCompanion(SaveHero& hero, const std::string& code) {
    const auto found = std::find_if(hero.companions.begin(), hero.companions.end(),
                                    [&](const SaveEntry& entry) { return entry.code == code; });
    if (found != hero.companions.end()) hero.companions.erase(found);
}

std::vector<CompanionData> LoadCompanions(const std::string& directory) {
    std::vector<CompanionData> companions;
    std::error_code error;
    for (const auto& file : std::filesystem::directory_iterator(directory, error)) {
        if (file.path().extension() != ".xml") continue;
        const auto document = LoadBinaryXml(file.path().string());
        const XmlElement* root = document ? document->Child("Companion") : nullptr;
        const XmlElement* data = root ? root->Child("Data") : nullptr;
        if (!data) continue;
        const XmlElement* text = root->Child("Text");
        companions.push_back({root->Attribute("id"), data->Attribute("home"), std::atoi(data->Attribute("uses").c_str()),
                              text ? std::atoi(text->Attribute("age").c_str()) : 0});
    }
    std::sort(companions.begin(), companions.end(),
              [](const CompanionData& a, const CompanionData& b) { return a.code < b.code; });
    return companions;
}

CompanionStatus StatusOf(const SaveHero& hero, const CompanionData& companion) {
    if (CompanionSelected(hero, companion.code)) return CompanionStatus::InParty;
    if (hero.location != companion.home) return CompanionStatus::Away;
    return PartySize(hero) < kPartySize ? CompanionStatus::CanRejoin : CompanionStatus::PartyFull;
}

bool DismissCompanion(SaveHero& hero, const CompanionData& companion) {
    for (SaveEntry& entry : hero.companions) {
        if (entry.code != companion.code || !CompanionSelected(hero, companion.code)) continue;
        const std::uint32_t count = (entry.value & 0xffff) + 1;
        entry.value = (entry.value & 0xff000000u) | count;  // byte 6 a zero
        if (companion.uses > 0 && static_cast<int>(count) >= companion.uses) RemoveCompanion(hero, companion.code);
        return true;
    }
    return false;
}

bool RejoinCompanion(SaveHero& hero, const CompanionData& companion) {
    if (!HasCompanion(hero, companion.code) || StatusOf(hero, companion) != CompanionStatus::CanRejoin) return false;
    for (SaveEntry& entry : hero.companions) {
        if (entry.code == companion.code) entry.value |= 0x10000u;
    }
    return true;
}

}  // namespace wargstone
