// Mostra il negozio come lo vedrebbe l'eroe salvato. Non tocca il salvataggio.
//   play_shop [BATTAGLIE VITTORIE]     (per allineare la merce a una partita più avanzata)
#include <cstdio>
#include <cstdlib>
#include <string>

#include "HeroSave.hpp"
#include "Shop.hpp"
#include "TextLibrary.hpp"

using namespace wargstone;

int main(int argc, char** argv) {
    const auto records = ReadSaveRecords("analysis/save/pq/BESLES-54995/BESLES-54995");
    auto hero = records && !records->empty() ? ParseHero(records->front()) : std::nullopt;
    const ItemTable table = LoadItemTable("analysis/pak/Assets/Items");
    if (!hero || table.empty()) {
        std::printf("salvataggio o oggetti non trovati: eseguire dalla radice del progetto\n");
        return 2;
    }
    if (argc == 3) {
        hero->battles = static_cast<std::int16_t>(std::atoi(argv[1]));
        hero->wins = static_cast<std::int16_t>(std::atoi(argv[2]));
    }
    TextLibrary texts;
    texts.Load("analysis/pak/Italian/StandardItemsText.xml");
    const auto print = [&](const char* title, const std::vector<ShopRow>& rows) {
        static const char* const kHeadings[] = {"Elmi e corone", "Abiti e corazze", "Armi", "Varie"};
        std::printf("\n== %s ==\n", title);
        for (const ShopRow& row : rows) {
            if (row.heading) {
                std::printf("--- %s ---\n", kHeadings[row.location]);
                continue;
            }
            const std::string name = texts.Get("[ITEM_" + row.code + "_NAME]");
            std::printf("  %5d  %s  %s%s\n", row.price, row.code.c_str(), name.c_str(),
                        row.allowed ? "" : "  (requisiti mancanti)");
        }
    };
    std::printf("battaglie %d, vittorie %d, oro %d\n", hero->battles, hero->wins, hero->gold);
    print("Compra", ShopStock(*hero, table));
    print("Vendi", ShopSales(*hero, table));
    return 0;
}
