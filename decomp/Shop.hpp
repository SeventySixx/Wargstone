// Il negozio delle città (cShopMenu) e l'ingresso di un oggetto nell'inventario. Nomi nostri.
// Evidenze: docs/analysis/shop.md
#pragma once

#include <string>
#include <vector>

#include "HeroSave.hpp"

namespace wargstone {

struct ShopItem {
    std::string code;
    int location = 0;  // 0 testa, 1 corpo, 2 arma, 3 varie
    int cost = 0, rarity = 0;
    int restriction = 0;  // 0 nessuna, 1 livello, 2 abilità
    int skill = 0, minimum = 0;
    int icon = 0;  // casella di bmp_items
};
// La tabella degli oggetti nell'ordine del gioco: posizione, costo, codice. [Verificato] in memoria su PCSX2.
using ItemTable = std::vector<ShopItem>;
constexpr int kRunicCost = 4;  // [Letta] 0x00199628: il costo di un oggetto forgiato
// Legge tutti gli .xml della cartella (Assets/Items).
ItemTable LoadItemTable(const std::string& directory);
const ShopItem* FindItem(const ItemTable& table, const std::string& code);

bool CanUse(const SaveHero& hero, const ShopItem& item);  // 0x0018bed0

// [Letta] 0x0018b518: l'oggetto entra una volta sola, e subito indossato se la posizione è libera e l'eroe può
// usarlo. Un codice fuori tabella (oggetti runici) entra non indossato.
void AcquireItem(SaveHero& hero, const std::string& code, const ItemTable& table);
// [Letto] 0x0018bbb0 / 0x00149fd0: indossa l'oggetto, togliendo quello nella stessa posizione.
void EquipItem(SaveHero& hero, const std::string& code, const ItemTable& table);
// [Letto] 0x0018b4c0.
bool Wearing(const SaveHero& hero, const std::string& code);

struct ShopRow {
    bool heading = false;
    int location = 0;
    std::string code;  // vuoto per le intestazioni
    int price = 0;
    bool allowed = false;  // per comprare: l'eroe può usarlo
};

// La merce in vendita (0x0014d230): dipende da iniziale del nome, battaglie e vittorie, non dalla città.
// Le rune degli altri eroi (0x0014dc48, con la Forgia) non sono ricostruite.
std::vector<ShopRow> ShopStock(const SaveHero& hero, const ItemTable& table);
// Gli oggetti che l'eroe può vendere (0x0014e620): non indossati e con un costo; a un quarto del prezzo.
std::vector<ShopRow> ShopSales(const SaveHero& hero, const ItemTable& table);

bool Buy(SaveHero& hero, const ShopRow& row, const ItemTable& table);  // 0x0014bb80
bool Sell(SaveHero& hero, const ShopRow& row);                         // 0x0014be30

}  // namespace wargstone
