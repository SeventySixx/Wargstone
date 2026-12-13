#include "Shop.hpp"

#include <algorithm>
#include <cstdlib>
#include <filesystem>
#include <tuple>

#include "BinaryXml.hpp"
#include "QuestWorld.hpp"
#include "cDice.hpp"

namespace wargstone {

namespace {

constexpr int kStockSize = 20, kTries = 1000, kGoldCap = 99999;
constexpr std::ptrdiff_t kSortThreshold = 16;

int IndexOf(const char* const* names, int count, const std::string& value) {
    for (int i = 0; i < count; ++i) {
        if (value == names[i]) return i;
    }
    return 0;
}

// [Letta] 0x00149e58, senza le righe delle rune: per posizione, prima l'intestazione, poi per prezzo.
bool Before(const ShopRow& a, const ShopRow& b) {
    if (a.location != b.location) return a.location < b.location;
    if (a.heading || b.heading) return a.heading && !b.heading;
    return a.price < b.price;
}

// L'ordinamento del gioco (0x0029a0c8, introsort della STL SGI), perché l'ordine fra righe equivalenti sia lo stesso.
// Il ripiego a heapsort non serve con così poche righe.
void QuickPass(ShopRow* first, ShopRow* last) {
    while (last - first > kSortThreshold) {
        const ShopRow a = *first, b = first[(last - first) / 2], c = *(last - 1);
        const ShopRow pivot = Before(a, b) ? (Before(b, c) ? b : Before(a, c) ? c : a)
                                           : (Before(a, c) ? a : Before(b, c) ? c : b);
        ShopRow* low = first;
        ShopRow* high = last;
        while (true) {
            while (Before(*low, pivot)) ++low;
            --high;
            while (Before(pivot, *high)) --high;
            if (!(low < high)) break;
            std::swap(*low, *high);
            ++low;
        }
        QuickPass(low, last);
        last = low;
    }
}

void SortRows(std::vector<ShopRow>& rows) {
    QuickPass(rows.data(), rows.data() + rows.size());
    for (std::size_t i = 1; i < rows.size(); ++i) {  // inserimento finale
        for (std::size_t j = i; j > 0 && Before(rows[j], rows[j - 1]); --j) std::swap(rows[j], rows[j - 1]);
    }
}

void AddHeadings(std::vector<ShopRow>& rows) {
    bool used[4] = {};
    for (const ShopRow& row : rows) used[row.location & 3] = true;
    for (int location = 0; location < 4; ++location) {
        if (!used[location]) continue;
        ShopRow heading;
        heading.heading = true;
        heading.location = location;
        rows.push_back(heading);
    }
}

}  // namespace

ItemTable LoadItemTable(const std::string& directory) {
    static const char* const kLocations[] = {"head", "body", "weapon", "misc"};
    static const char* const kRestrictions[] = {"none", "level", "skill"};
    static const char* const kSkills[] = {"earth", "fire", "air", "water", "battle", "cunning", "morale"};
    ItemTable table;
    std::error_code error;
    for (const auto& file : std::filesystem::directory_iterator(directory, error)) {
        if (file.path().extension() != ".xml") continue;
        const auto document = LoadBinaryXml(file.path().string());
        const XmlElement* root = document ? document->Child("Item") : nullptr;
        const XmlElement* data = root ? root->Child("Data") : nullptr;
        const XmlElement* shop = root ? root->Child("Shop") : nullptr;
        if (!data || !shop) continue;
        ShopItem item;
        item.code = root->Attribute("id");
        item.location = IndexOf(kLocations, 4, data->Attribute("location"));
        item.cost = std::atoi(shop->Attribute("cost").c_str());
        item.rarity = std::atoi(shop->Attribute("rarity").c_str());
        if (const XmlElement* limit = root->Child("Restriction")) {
            item.restriction = IndexOf(kRestrictions, 3, limit->Attribute("type"));
            item.skill = IndexOf(kSkills, 7, limit->Attribute("skill"));
            item.minimum = std::atoi(limit->Attribute("level").c_str());
        }
        if (const XmlElement* art = root->Child("Graphics")) item.icon = std::atoi(art->Attribute("icon").c_str());
        table.push_back(item);
    }
    std::sort(table.begin(), table.end(), [](const ShopItem& a, const ShopItem& b) {
        return std::tie(a.location, a.cost, a.code) < std::tie(b.location, b.cost, b.code);
    });
    return table;
}

const ShopItem* FindItem(const ItemTable& table, const std::string& code) {
    const auto found = std::find_if(table.begin(), table.end(), [&](const ShopItem& item) { return item.code == code; });
    return found == table.end() ? nullptr : &*found;
}

bool CanUse(const SaveHero& hero, const ShopItem& item) {
    if (item.restriction == 1) return item.minimum <= hero.level;
    if (item.restriction == 2) return item.minimum <= hero.skills[item.skill];
    return true;
}

void AcquireItem(SaveHero& hero, const std::string& code, const ItemTable& table) {
    if (HasItem(hero, code)) return;
    const ShopItem* item = FindItem(table, code);
    bool wear = item && CanUse(hero, *item);
    for (const SaveEntry& other : hero.inventory) {
        if (!wear || (other.value & 0xff) == 0) continue;
        const ShopItem* worn = FindItem(table, other.code);
        if (worn && worn->location == item->location) wear = false;
    }
    hero.inventory.push_back({code, wear ? 1u : 0u});
}

void EquipItem(SaveHero& hero, const std::string& code, const ItemTable& table) {
    const ShopItem* chosen = FindItem(table, code);
    if (!chosen) return;
    for (SaveEntry& item : hero.inventory) {
        const ShopItem* data = FindItem(table, item.code);
        if (item.code == code) item.value = 1;
        else if (data && data->location == chosen->location) item.value = 0;
    }
}

bool Wearing(const SaveHero& hero, const std::string& code) {
    for (const SaveEntry& item : hero.inventory) {
        if (item.code == code && (item.value & 0xff) != 0) return true;
    }
    return false;
}

std::vector<ShopRow> ShopStock(const SaveHero& hero, const ItemTable& table) {
    const std::uint32_t initial = hero.name.empty() ? 0 : hero.name.front();
    cDice dice(initial | static_cast<std::uint32_t>(hero.battles) << 8 | static_cast<std::uint32_t>(hero.wins) << 16);
    // Ogni oggetto compare nell'urna tante volte quanto la sua rarità; si estraggono fino a 20 oggetti diversi.
    std::vector<int> urn, picked;
    for (std::size_t i = 0; i < table.size(); ++i) urn.insert(urn.end(), std::max(table[i].rarity, 0), static_cast<int>(i));
    if (urn.empty()) return {};
    for (int tries = 0; tries < kTries && static_cast<int>(picked.size()) < kStockSize; ++tries) {
        const int index = urn[dice.Roll(0, static_cast<int>(urn.size()) - 1)];
        if (std::find(picked.begin(), picked.end(), index) == picked.end()) picked.push_back(index);
    }
    std::vector<ShopRow> rows;
    for (int index : picked) {
        const ShopItem& item = table[index];
        if (HasItem(hero, item.code)) continue;  // quelli già posseduti non si sostituiscono
        rows.push_back({false, item.location, item.code, item.cost, CanUse(hero, item)});
    }
    AddHeadings(rows);
    SortRows(rows);
    return rows;
}

std::vector<ShopRow> ShopSales(const SaveHero& hero, const ItemTable& table) {
    std::vector<ShopRow> rows;
    for (const SaveEntry& owned : hero.inventory) {
        if ((owned.value & 0xff) != 0) continue;
        const ShopItem* item = FindItem(table, owned.code);
        const bool runic = !item && !owned.code.empty() && owned.code[0] == 'J';
        const int cost = item ? item->cost : runic ? kRunicCost : 0;
        if (cost > 0) rows.push_back({false, item ? item->location : 0, owned.code, cost / 4, true});
    }
    AddHeadings(rows);
    SortRows(rows);
    return rows;
}

bool Buy(SaveHero& hero, const ShopRow& row, const ItemTable& table) {
    if (row.heading || !row.allowed || hero.gold < row.price || HasItem(hero, row.code)) return false;
    hero.gold = std::min(hero.gold - row.price, kGoldCap);
    AcquireItem(hero, row.code, table);
    return true;
}

bool Sell(SaveHero& hero, const ShopRow& row) {
    if (row.heading || !HasItem(hero, row.code)) return false;
    hero.gold = std::min(hero.gold + row.price, kGoldCap);
    // Difetto originale: per un oggetto runico il gioco paga ma cerca il codice fuori dalla tabella e non lo toglie.
    if (row.code[0] != 'J') RemoveItem(hero, row.code);
    return true;
}

}  // namespace wargstone
