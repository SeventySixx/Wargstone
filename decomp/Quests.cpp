#include "Quests.hpp"

#include <algorithm>
#include <cstdlib>
#include <cstring>

#include "BinaryXml.hpp"
#include "QuestWorld.hpp"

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

}  // namespace

std::optional<QuestData> LoadQuestData(const std::string& path) {
    const auto document = LoadBinaryXml(path);
    const XmlElement* root = document ? document->Child("Quest") : nullptr;
    const XmlElement* available = root ? root->Child("Available") : nullptr;
    if (!available) return std::nullopt;
    QuestData quest;
    quest.code = root->Attribute("id");
    if (const XmlElement* text = root->Child("Text")) {
        quest.name_tag = text->Attribute("name");
        quest.description_tag = text->Attribute("description");
    }
    if (const XmlElement* data = root->Child("Data")) {
        quest.can_abandon = data->Attribute("abandon") == "yes";
        quest.important = data->Attribute("important") == "yes";
        quest.icon = std::atoi(data->Attribute("icon").c_str());
    }
    const auto number = [&](const char* key) { return std::atoi(available->Attribute(key).c_str()); };
    quest.location = available->Attribute("location");
    for (const XmlElement& element : root->children) {
        if (element.name != "Battle") continue;
        QuestBattle battle;
        battle.monster = element.Attribute("monster");
        for (const XmlElement& e : element.children) {
            if (e.name == "Name" && !e.Attribute("tag").empty()) battle.name_tag = e.Attribute("tag");
            if (e.name == "Item") battle.items.push_back(e.Attribute("id"));
            if (e.name == "Spell") battle.spells.push_back(e.Attribute("id"));
            if (e.name != "Add") continue;
            constexpr const char* kSkills[7] = {"earth", "fire", "air", "water", "battle", "cunning", "morale"};
            for (int k = 0; k < 7; ++k) battle.skills[k] += std::atoi(e.Attribute(kSkills[k]).c_str());
            battle.level += std::atoi(e.Attribute("level").c_str());
            battle.life += std::atoi(e.Attribute("life").c_str());
        }
        quest.battles.push_back(battle);
    }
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

std::optional<Combatant> QuestOpponent(BattleSetup& setup, const QuestBattle& battle, int hero_level, bool scale) {
    const auto data = LoadMonsterData(setup.data_dir() + "/Monsters/" + battle.monster + ".xml");
    if (!data) return std::nullopt;
    return setup.Monster(battle.monster, data->base_level, false, battle.items, battle.spells,
                         [&](Combatant& monster, const MonsterData& loaded) {
                             for (int k = 0; k < 7; ++k) monster.skills[k] += battle.skills[k];
                             monster.level += battle.level;
                             monster.max_life = monster.life = monster.max_life + battle.life;
                             if (scale && monster.level < hero_level) GrowMonster(monster, loaded, hero_level);
                         });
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
        if (!companion.empty() && !CompanionSelected(hero, companion)) return false;
    }
    if (!quest.not_companion.empty() && CompanionSelected(hero, quest.not_companion)) return false;
    const auto has_award = [&](const std::string& code) { return !code.empty() && HasAward(hero, code); };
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
