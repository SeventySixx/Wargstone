#include "Quests.hpp"

#include <algorithm>
#include <cstdlib>
#include <cstring>

#include "BinaryXml.hpp"

namespace wargstone {

namespace {

const SaveEntry* Record(const SaveHero& hero, const std::string& code) {
    for (const SaveEntry& entry : hero.quests) {
        if (entry.code == code) return &entry;
    }
    return nullptr;
}

std::string ActiveCode(const SaveBytes<8>& entry) {
    const char* text = reinterpret_cast<const char*>(entry.data());
    return std::string(text, strnlen(text, 4));
}

bool HasItem(const SaveHero& hero, const std::string& code) {
    return std::any_of(hero.inventory.begin(), hero.inventory.end(),
                       [&](const SaveEntry& item) { return item.code == code; });
}

// [Letta] 0x0019fda8: conta solo il compagno con l'indicatore alto acceso.
bool HasCompanion(const SaveHero& hero, const std::string& code) {
    for (const SaveEntry& companion : hero.companions) {
        if (companion.code == code) return ((companion.value >> 16) & 0xff) != 0;
    }
    return false;
}

}  // namespace

std::optional<QuestData> LoadQuestData(const std::string& path) {
    const auto document = LoadBinaryXml(path);
    const XmlElement* root = document ? document->Child("Quest") : nullptr;
    const XmlElement* available = root ? root->Child("Available") : nullptr;
    if (!available) return std::nullopt;
    QuestData quest;
    quest.code = root->Attribute("id");
    if (const XmlElement* text = root->Child("Text")) quest.name_tag = text->Attribute("name");
    if (const XmlElement* data = root->Child("Data")) quest.can_abandon = data->Attribute("abandon") == "yes";
    const auto number = [&](const char* key) { return std::atoi(available->Attribute(key).c_str()); };
    quest.location = available->Attribute("location");
    quest.min_level = number("minlevel");
    quest.max_level = number("maxlevel");
    quest.repeat = number("repeat");
    for (int i = 0; i < 3; ++i) quest.done_quests[i] = available->Attribute("donequest" + std::to_string(i));
    for (int i = 0; i < 2; ++i) quest.companions[i] = available->Attribute("companion" + std::to_string(i));
    quest.not_done_quest = available->Attribute("notdonequest");
    quest.not_active_quest = available->Attribute("notactivequest");
    quest.not_companion = available->Attribute("notcompanion");
    quest.item = available->Attribute("item");
    quest.not_item = available->Attribute("notitem");
    quest.award = available->Attribute("award");
    quest.not_award = available->Attribute("notaward");
    return quest;
}

int QuestTries(const SaveHero& hero, const std::string& code) {
    const SaveEntry* entry = Record(hero, code);
    return entry ? entry->value & 0xffff : 0;
}

int QuestDone(const SaveHero& hero, const std::string& code) {
    const SaveEntry* entry = Record(hero, code);
    return entry ? (entry->value >> 16) & 0xffff : 0;
}

bool QuestActive(const SaveHero& hero, const std::string& code) {
    return std::any_of(hero.active_quests.begin(), hero.active_quests.end(),
                       [&](const SaveBytes<8>& entry) { return ActiveCode(entry) == code; });
}

bool QuestAvailable(const QuestData& quest, const SaveHero& hero, const std::string& location, bool ignore_min_level) {
    if (!quest.location.empty() && quest.location != location) return false;
    if (QuestActive(hero, quest.code)) return false;
    if (!ignore_min_level && hero.level < quest.min_level) return false;
    if (quest.max_level < hero.level) return false;
    if (quest.repeat > 0 && QuestDone(hero, quest.code) >= quest.repeat) return false;
    for (const std::string& other : quest.done_quests) {
        if (!other.empty() && QuestDone(hero, other) < 1) return false;
    }
    if (!quest.not_done_quest.empty() && QuestDone(hero, quest.not_done_quest) > 0) return false;
    if (!quest.not_active_quest.empty() && QuestActive(hero, quest.not_active_quest)) return false;
    if (!quest.item.empty() && !HasItem(hero, quest.item)) return false;
    if (!quest.not_item.empty() && HasItem(hero, quest.not_item)) return false;
    for (const std::string& companion : quest.companions) {
        if (!companion.empty() && !HasCompanion(hero, companion)) return false;
    }
    if (!quest.not_companion.empty() && HasCompanion(hero, quest.not_companion)) return false;
    const auto has_award = [&](const std::string& code) {
        return !code.empty() && std::find(hero.awards.begin(), hero.awards.end(), code) != hero.awards.end();
    };
    if (!quest.award.empty() && !has_award(quest.award)) return false;
    // Difetto originale: il divieto confronta i premi con `award` invece che con `notaward`.
    if (!quest.not_award.empty() && has_award(quest.award)) return false;
    return true;
}

bool AcceptQuest(SaveHero& hero, const std::string& code) {
    if (hero.active_quests.size() >= kActiveQuests || QuestActive(hero, code) || code.size() != 4) return false;
    SaveBytes<8> entry{};  // codice, percentuale (16 bit), due byte non usati
    std::memcpy(entry.data(), code.data(), 4);
    hero.active_quests.push_back(entry);
    return true;
}

void FinishQuest(SaveHero& hero, const std::string& code, bool success) {
    const auto active = std::find_if(hero.active_quests.begin(), hero.active_quests.end(),
                                     [&](const SaveBytes<8>& entry) { return ActiveCode(entry) == code; });
    if (active != hero.active_quests.end()) hero.active_quests.erase(active);
    // [Letta] 0x0018b0e8: tentativi nei 16 bit bassi, successi in quelli alti, voci in ordine di missione
    // ([Ipotesi] l'ordine del gestore è quello dei codici).
    auto entry = std::find_if(hero.quests.begin(), hero.quests.end(),
                              [&](const SaveEntry& quest) { return quest.code >= code; });
    if (entry == hero.quests.end() || entry->code != code) entry = hero.quests.insert(entry, {code, 0});
    entry->value += success ? 0x10001 : 1;
}

std::vector<std::int32_t> ReadQuestState(const SaveHero& hero, std::size_t count) {
    std::vector<std::int32_t> values;
    const auto& bytes = hero.quest_state;
    std::size_t at = 0;
    while (values.size() < count && at < bytes.size()) {
        std::int32_t value = bytes[at++];
        if (value == 0xff) {
            if (at + 4 > bytes.size()) break;
            std::memcpy(&value, bytes.data() + at, 4);
            at += 4;
        }
        values.push_back(value);
    }
    return values;
}

bool WriteQuestState(SaveHero& hero, const std::vector<std::int32_t>& values) {
    // I byte dopo l'ultimo valore restano quelli di prima.
    auto bytes = hero.quest_state;
    std::size_t at = 0;
    for (const std::int32_t value : values) {
        const bool small = static_cast<std::uint32_t>(value) < 0xff;
        if (at + (small ? 1 : 5) > bytes.size()) return false;
        bytes[at++] = small ? static_cast<unsigned char>(value) : 0xff;
        if (!small) {
            std::memcpy(bytes.data() + at, &value, 4);
            at += 4;
        }
    }
    hero.quest_state = bytes;
    return true;
}

}  // namespace wargstone
