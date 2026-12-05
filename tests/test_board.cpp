#include <cstdio>
#include <cstdlib>
#include <random>

#include "cGridManager.hpp"

using namespace wargstone;

#define CHECK(condition)                                              \
    do {                                                              \
        if (!(condition)) {                                           \
            std::printf("fallito, riga %d: %s\n", __LINE__, #condition); \
            std::exit(1);                                             \
        }                                                             \
    } while (false)

namespace {

cGridManager Row(std::initializer_list<Gem> gems) {
    cGridManager grid;
    int x = 0;
    for (Gem gem : gems) grid.set(x++, 1, gem);
    return grid;
}

}  // namespace

int main() {
    using enum Gem;

    CHECK(Compatible(Fire, Fire) && Compatible(Skull, RedSkull) && Compatible(WildcardX2, Water));
    CHECK(!Compatible(Empty, Empty) && !Compatible(WildcardX2, Gold) && !Compatible(Fire, Water));
    CHECK(!Compatible(WildcardX2, Skull));

    auto match = Row({Gold, Gold, Gold, Fire}).MatchLine(0, 1, true);
    CHECK(match && match->length == 3 && match->totals[5] == 3 && match->multiplier == 1);
    CHECK(!Row({Gold, Gold, Gold}).MatchLine(1, 1, true));  // già contata dalla cella precedente
    CHECK(!Row({Gold, Gold, Fire}).MatchLine(0, 1, true));

    match = Row({Skull, RedSkull, Skull}).MatchLine(0, 1, true);
    CHECK(match && match->totals[4] == 7 && match->totals[7] == 1 && match->red_skulls.size() == 1);

    // Jolly: riferimento alla prima gemma di mana, moltiplicatori in prodotto.
    match = Row({WildcardX2, WildcardX3, Air, Air}).MatchLine(0, 1, true);
    CHECK(match && match->length == 4 && match->multiplier == 6 && match->totals[2] == 12);
    CHECK(!Row({WildcardX2, Gold, Gold}).MatchLine(0, 1, true));
    CHECK(!Row({WildcardX2, WildcardX2, WildcardX2}).MatchLine(0, 1, true));
    match = Row({Fire, WildcardX2, Fire}).MatchLine(0, 1, true, 10.0f);
    CHECK(match && match->multiplier == 3 && match->totals[1] == 6);  // 2.2 arrotondato in su

    cGridManager column;
    for (int y = 0; y < cGridManager::kRows; ++y) column.set(7, y, Water);
    match = column.MatchLine(7, 0, false);
    CHECK(match && match->length == 8 && match->totals[3] == 8);  // al massimo 8

    // Valore noto di MT19937: la 10000ª uscita con seme 5489 è 4123659995.
    cDice dice(5489);
    for (int i = 1; i < 10000; ++i) dice.Next();
    CHECK(dice.Next() == (4123659995u & 0xFFFFu));
    CHECK(cDice::Face(0, 100) == 1 && cDice::Face(0xFFFF, 100) == 100 && cDice::Face(0x8000, 100) == 51);

    cDice random(1);
    for (int seed = 0; seed < 200; ++seed) {
        const auto gems = MakeInitialGems(random);
        for (int a = 0; a < 8; ++a) {
            for (int i = 0; i < 8; ++i) {
                const Gem gem = gems[a * 8 + i];
                CHECK(gem != Empty && !IsWildcard(gem));
                if (i < 6) CHECK(!(Compatible(gem, gems[a * 8 + i + 1]) && Compatible(gem, gems[a * 8 + i + 2])));
                if (a < 6) CHECK(!(Compatible(gem, gems[a * 8 + i + 8]) && Compatible(gem, gems[a * 8 + i + 16])));
            }
        }
    }
    for (int i = 0; i < 1000; ++i) {
        CHECK(IsWildcard(RandomWildcard(random)));
        CHECK(RandomIncomingGem(random, true) != Empty);
    }
    return 0;
}
