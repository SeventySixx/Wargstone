// Classifica dei record (cHiScoreTable).
#include <cstdio>
#include <cstdlib>
#include <fstream>
#include <iterator>

#include "cHiScoreTable.hpp"

using namespace wargstone;

#define CHECK(condition) \
    do { \
        if (!(condition)) { std::printf("riga %d: %s\n", __LINE__, #condition); std::exit(1); } \
    } while (0)

int main() {
    // Sconfitta: 500 meno i danni subiti. Vittoria: a pari livello e vita, 10 giri, normale.
    CHECK(BattleScore({1, 52, 0}, {}, {}) == 448);
    CHECK(BattleScore({10, 100, 100}, {{10, 100, 100, 3}}, {true, 10}) == (1350 + 1000 + 300 + 1000) * 2 / 3);
    CHECK(BattleScore({50, 500, 1}, {{1, 10, 0, 0}}, {true, 200, 0, 0, 0}) == 1);

    cHiScoreTable table;
    for (int i = 1; i <= 20; ++i) CHECK(table.Add({i * 10, u"Eroe", u"Mago", u"Ratto", u"01-01-26", i}));
    CHECK(table.Entries().size() == 20 && table.Entries().front().score == 200 && table.Entries().back().score == 10);
    CHECK(!table.Qualifies(10) && !table.Add({10}) && table.Qualifies(11));
    CHECK(table.Add({100, u"Nuovo"}));
    CHECK(table.Entries().size() == 20 && table.Entries().back().score == 20);
    CHECK(table.Entries()[10].score == 100 && table.Entries()[10].name == u"Eroe" &&
          table.Entries()[11].name == u"Nuovo");

    cHiScoreTable copy;
    CHECK(!copy.Load({1, 2, 3}) && copy.Load(table.Save()) && copy.Save() == table.Save());

    // Tabella copiata dalla memoria del gioco, se presente.
    std::ifstream file("analysis/hiscore_single.bin", std::ios::binary);
    if (file) {
        const std::vector<std::uint8_t> data((std::istreambuf_iterator<char>(file)), std::istreambuf_iterator<char>());
        CHECK(copy.Load(data) && !copy.Entries().empty());
        const HiScoreEntry& first = copy.Entries().front();
        CHECK(first.score == 448 && first.name == u"Forthas" && first.opponent == u"Mau" && first.level == 1);
    }
    std::printf("record: tutto bene\n");
    return 0;
}
