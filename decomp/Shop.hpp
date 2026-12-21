// The city shop (cShopMenu) and the entry of an item into the inventory. Our names. Evidence: docs/public/TECHNICAL_NOTES.md
#pragma once

#include <string>
#include <vector>

#include "HeroSave.hpp"

namespace wargstone {

struct ShopItem {
    std::string code;
    int location = 0;  // 0 head, 1 body, 2 weapon, 3 misc
    int cost = 0, rarity = 0;
    int restriction = 0;  // 0 none, 1 level, 2 skill
    int skill = 0, minimum = 0;
    int icon = 0;  // cell of bmp_items
};
// The item table in the game's order: position, cost, code. [Verified] in memory on PCSX2.
using ItemTable = std::vector<ShopItem>;
constexpr int kRunicCost = 4;  // [Read] 0x00199628: the cost of a forged item
// Reads all the .xml files of the folder (Assets/Items).
ItemTable LoadItemTable(const std::string& directory);
const ShopItem* FindItem(const ItemTable& table, const std::string& code);

bool CanUse(const SaveHero& hero, const ShopItem& item);  // 0x0018bed0

// [Read] 0x0018b518: the item enters only once, and is worn at once if the position is free and the hero can use it. A
// code outside the table (runic items) enters unworn.
void AcquireItem(SaveHero& hero, const std::string& code, const ItemTable& table);
// [Read] 0x0018bbb0 / 0x00149fd0: wears the item, removing the one in the same position.
void EquipItem(SaveHero& hero, const std::string& code, const ItemTable& table);
// [Read] 0x0018b4c0.
bool Wearing(const SaveHero& hero, const std::string& code);

struct ShopRow {
    bool heading = false;
    int location = 0;
    std::string code;  // empty for the headers
    int price = 0;
    bool allowed = false;  // to buy: the hero can use it
};

// The goods on sale (0x0014d230): they depend on the name's initial, battles and wins, not on the city. The runes of
// the other heroes (0x0014dc48, with the Forge) are not reconstructed.
std::vector<ShopRow> ShopStock(const SaveHero& hero, const ItemTable& table);
// The items the hero can sell (0x0014e620): not worn and with a cost; at a quarter of the price.
std::vector<ShopRow> ShopSales(const SaveHero& hero, const ItemTable& table);

bool Buy(SaveHero& hero, const ShopRow& row, const ItemTable& table);  // 0x0014bb80
bool Sell(SaveHero& hero, const ShopRow& row);                         // 0x0014be30

}  // namespace wargstone
