#include "HeroSave.hpp"

#include <algorithm>
#include <cstring>
#include <fstream>
#include <iterator>
#include <type_traits>

namespace wargstone {

namespace {

constexpr std::size_t kBlockName = 64, kBlockData = 0x2000, kBlock = 4 + kBlockName + kBlockData, kBlocks = 11;

struct Reader {
    const std::vector<std::uint8_t>& data;
    std::size_t at = 0;
    bool ok = true;
    void Raw(void* out, std::size_t size) {
        if (!ok || size > data.size() - at) {
            ok = false;
            return;
        }
        if (size) std::memcpy(out, data.data() + at, size);
        at += size;
    }
    // The number of entries cannot exceed the bytes left.
    std::size_t Count(std::size_t current) {
        std::int32_t count = static_cast<std::int32_t>(current);
        Raw(&count, 4);
        if (count < 0 || static_cast<std::size_t>(count) > data.size() - at) ok = false;
        return ok ? static_cast<std::size_t>(count) : 0;
    }
};

struct Writer {
    std::vector<std::uint8_t> data;
    bool ok = true;
    void Raw(const void* in, std::size_t size) {
        const auto* bytes = static_cast<const std::uint8_t*>(in);
        data.insert(data.end(), bytes, bytes + size);
    }
    std::size_t Count(std::size_t current) {
        const std::int32_t count = static_cast<std::int32_t>(current);
        Raw(&count, 4);
        return current;
    }
};

// A single list of the fields for both directions.
template <class S, class T>
    requires std::is_arithmetic_v<T>
void Io(S& s, T& value) {
    s.Raw(&value, sizeof value);
}
template <class S, class T, std::size_t N>
void Io(S& s, std::array<T, N>& value) {
    for (T& item : value) Io(s, item);
}
template <class S>
void Code(S& s, std::string& code) {
    code.resize(4, '\0');
    s.Raw(code.data(), 4);
}
template <class S>
void Io(S& s, std::u16string& text) {
    std::int16_t length = static_cast<std::int16_t>(text.size());
    Io(s, length);
    if (length < 0 || length > 1024) {
        s.ok = false;
        return;
    }
    text.resize(static_cast<std::size_t>(length));
    s.Raw(text.data(), text.size() * 2);
}
template <class S>
void Io(S& s, SaveEntry& entry) {
    Code(s, entry.code);
    Io(s, entry.value);
}
template <class S>
void Io(S& s, ClassSpell& spell) {
    Code(s, spell.code);
    std::uint8_t equipped = spell.equipped, unlocked = spell.unlocked;
    std::int16_t level = static_cast<std::int16_t>(spell.level);
    Io(s, equipped);
    Io(s, unlocked);
    Io(s, level);
    Io(s, spell.source);
    spell.equipped = equipped != 0;
    spell.unlocked = unlocked != 0;
    spell.level = level;
}
template <class S, class T>
void List(S& s, std::vector<T>& items) {
    items.resize(s.Count(items.size()));
    for (T& item : items) Io(s, item);
}
template <class S>
void Codes(S& s, std::vector<std::string>& codes) {
    codes.resize(s.Count(codes.size()));
    for (std::string& code : codes) Code(s, code);
}

template <class S>
void Fields(S& s, SaveHero& h) {
    Io(s, h.version);
    Io(s, h.id);
    Io(s, h.name);
    Io(s, h.portrait);
    Io(s, h.portrait_variant);
    Io(s, h.skills);
    Io(s, h.max_life);
    Io(s, h.level);
    Io(s, h.xp);
    Io(s, h.life);
    Io(s, h.mana);
    Code(s, h.profession);
    Io(s, h.profession_index);
    Io(s, h.gold);
    Io(s, h.battles);
    Io(s, h.wins);
    Io(s, h.unknown_1b2);
    Io(s, h.skill_points);
    List(s, h.class_spells);
    List(s, h.monster_record);
    List(s, h.inventory);
    List(s, h.quests);
    List(s, h.places);
    Code(s, h.location);
    Io(s, h.last_part);
    List(s, h.active_quests);
    if (!h.active_quests.empty()) Io(s, h.quest_state);
    List(s, h.ruins);
    List(s, h.more_ruins);
    Code(s, h.last_encounter);
    Io(s, h.unknown_1f0);
    Codes(s, h.encounters);
    List(s, h.captured);
    List(s, h.mounts);
    Io(s, h.mount);
    Codes(s, h.awards);
    List(s, h.rumors);
    Io(s, h.buildings);
    Io(s, h.date);
    List(s, h.companions);
    Codes(s, h.runes);
    List(s, h.messages);
    Io(s, h.unknown_1a4);
    Io(s, h.skill_purchases);
}

}  // namespace

std::optional<SaveHero> ParseHero(const std::vector<std::uint8_t>& record) {
    Reader reader{record};
    SaveHero hero;
    Fields(reader, hero);
    if (!reader.ok || reader.at != record.size()) return std::nullopt;
    return hero;
}

std::vector<std::uint8_t> WriteHero(const SaveHero& hero) {
    Writer writer;
    SaveHero copy = hero;
    Fields(writer, copy);
    return writer.data;
}

std::uint32_t Crc32(const std::uint8_t* data, std::size_t size) {
    std::uint32_t crc = 0xffffffffu;
    for (std::size_t i = 0; i < size; ++i) {
        crc ^= data[i];
        for (int bit = 0; bit < 8; ++bit) crc = (crc >> 1) ^ (0xedb88320u & (0u - (crc & 1u)));
    }
    return ~crc;
}

std::optional<std::vector<std::uint8_t>> BuildSaveFile(const std::vector<std::uint8_t>& original,
                                                       const std::vector<SaveHero>& heroes,
                                                       const std::vector<std::uint8_t>& records) {
    constexpr std::size_t kSize = 12 + kBlocks * kBlock;
    if (heroes.size() > kBlocks - 1) return std::nullopt;
    std::vector<std::uint8_t> file = original.size() == kSize ? original : std::vector<std::uint8_t>(kSize, 0);
    std::fill(file.begin() + static_cast<std::ptrdiff_t>(12 + kBlock), file.end(), std::uint8_t{0});
    for (std::size_t i = 0; i < heroes.size(); ++i) {
        const std::vector<std::uint8_t> record = WriteHero(heroes[i]);
        const std::size_t name = heroes[i].name.size() * 2;
        if (record.size() > kBlockData || name >= kBlockName) return std::nullopt;
        const std::size_t at = 12 + (i + 1) * kBlock;
        const auto used = static_cast<std::uint32_t>(record.size());
        std::memcpy(file.data() + at, &used, 4);
        if (name) std::memcpy(file.data() + at + 4, heroes[i].name.data(), name);
        std::memcpy(file.data() + at + 4 + kBlockName, record.data(), record.size());
    }
    if (records.size() == kSaveRecordsSize) {
        std::copy(records.begin(), records.end(), file.begin() + static_cast<std::ptrdiff_t>(kSaveRecordsAt));
    }
    const std::uint32_t header[3] = {0x3f3, Crc32(file.data() + 12, file.size() - 12),
                                     static_cast<std::uint32_t>(file.size() - 12)};
    std::memcpy(file.data(), header, sizeof header);
    return file;
}

std::optional<std::vector<std::vector<std::uint8_t>>> ReadSaveRecords(const std::string& path) {
    std::ifstream in(path, std::ios::binary);
    const std::vector<std::uint8_t> file{std::istreambuf_iterator<char>(in), std::istreambuf_iterator<char>()};
    if (file.size() != 12 + kBlocks * kBlock) return std::nullopt;
    std::uint32_t header[3];
    std::memcpy(header, file.data(), sizeof header);
    if (header[0] != 0x3f3 || header[2] != file.size() - 12 || header[1] != Crc32(file.data() + 12, file.size() - 12)) {
        return std::nullopt;
    }
    std::vector<std::vector<std::uint8_t>> records;
    for (std::size_t block = 1; block < kBlocks; ++block) {
        const std::size_t at = 12 + block * kBlock;
        std::uint32_t used = 0;
        std::memcpy(&used, file.data() + at, 4);
        if (used == 0 || used > kBlockData) continue;
        const auto begin = file.begin() + static_cast<std::ptrdiff_t>(at + 4 + kBlockName);
        records.emplace_back(begin, begin + used);
    }
    return records;
}

HeroSetup SaveHero::Setup() const {
    HeroSetup setup;
    setup.state = Progress().State();
    setup.profession = profession;
    if (mount >= 0 && mount < static_cast<std::int32_t>(mounts.size())) {
        setup.mount = mounts[mount].code;
        setup.state.mount_level = static_cast<int>(mounts[mount].value);
    }
    for (const SaveEntry& item : inventory) {
        if (item.value & 0xff) setup.items.push_back(item.code);
    }
    for (const SaveEntry& companion : companions) {  // only those in the group (0x00193a98, byte 6)
        if ((companion.value >> 16) & 0xff) setup.companions.push_back(companion.code);
    }
    return setup;
}

bool SaveHero::CanCapture(const MonsterData& monster) const {
    if (!buildings[0] || monster.boss) return false;
    if (std::find(monster.types.begin(), monster.types.end(), "City") != monster.types.end()) return false;
    const auto same = [&](const SaveEntry& entry) { return entry.code == monster.code; };
    if (std::any_of(captured.begin(), captured.end(), same) || std::any_of(mounts.begin(), mounts.end(), same)) {
        return false;
    }
    return std::any_of(monster_record.begin(), monster_record.end(),
                       [&](const SaveEntry& entry) { return same(entry) && (entry.value >> 16) >= 3; });
}

void SaveHero::AddCaptured(const MonsterData& monster) {
    (monster.rideable ? mounts : captured).push_back({monster.code, 1});
}

std::vector<std::string> SaveHero::Studiable(const std::vector<MonsterData>& prisoners) const {
    std::vector<std::string> codes;
    for (const MonsterData& monster : prisoners) {
        for (const std::string& code : monster.teaches) {
            const bool known = std::any_of(class_spells.begin(), class_spells.end(),
                                           [&](const ClassSpell& spell) { return spell.code == code; });
            if (!known && std::find(codes.begin(), codes.end(), code) == codes.end()) codes.push_back(code);
        }
    }
    return codes;
}

void SaveHero::Learn(const std::string& code) {
    const auto equipped = std::count_if(class_spells.begin(), class_spells.end(),
                                        [](const ClassSpell& spell) { return spell.equipped; });
    class_spells.push_back({code, 0, equipped < kSpellSlots, true, 2});
}

void SaveHero::AddItem(const std::string& code) {
    const bool owned = std::any_of(inventory.begin(), inventory.end(),
                                   [&](const SaveEntry& item) { return item.code == code; });
    if (!owned) inventory.push_back({code, 0});
}

int SaveHero::LevelUp(const ProfessionData& data) {
    HeroProgress progress = Progress();
    const int gained = wargstone::LevelUp(progress, data);
    if (gained) {
        level = progress.level;
        skill_points = static_cast<std::int16_t>(progress.skill_points);
        class_spells = progress.spells;
        unknown_1a4 = 0;
    }
    return gained;
}

HeroProgress SaveHero::Progress() const {
    HeroProgress progress;
    progress.profession = profession;
    progress.level = level;
    progress.xp = xp;
    progress.gold = gold;
    progress.skill_points = skill_points;
    progress.skill_purchases = skill_purchases;
    for (int k = 0; k < 7; ++k) progress.skills[k] = skills[k];
    progress.spells = class_spells;
    return progress;
}

}  // namespace wargstone
