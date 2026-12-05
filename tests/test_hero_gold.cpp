#include <cstdio>
#include <cstdlib>

#include "cHero.hpp"

using namespace wargstone;

#define CHECK(condition)                                              \
    do {                                                              \
        if (!(condition)) {                                           \
            std::printf("fallito, riga %d: %s\n", __LINE__, #condition); \
            std::exit(1);                                             \
        }                                                             \
    } while (false)

int main() {
    cHero hero(100);
    CHECK(!hero.dirty());
    hero.AddGold(50, 0);
    CHECK(hero.gold() == 150 && hero.dirty());

    hero.AddGold(200000, 0);
    CHECK(hero.gold() == cHero::kMaxGold);

    hero.SubtractGold(200000);
    CHECK(hero.gold() == 0);

    // Comportamenti dell'originale: AddGold non limita in basso, SubtractGold non limita in alto.
    hero.AddGold(-5, 0);
    CHECK(hero.gold() == -5);
    cHero rich(cHero::kMaxGold);
    rich.SubtractGold(-10);
    CHECK(rich.gold() == cHero::kMaxGold + 10);

    const ReceiveGoldHook absent = [](float, float) -> std::optional<ScriptResult> { return std::nullopt; };
    const ReceiveGoldHook half_more = [](float value, float index) -> std::optional<ScriptResult> {
        CHECK(index == 1.0f);
        return ScriptResult{true, value * 1.5f};
    };
    const ReceiveGoldHook broken = [](float, float) -> std::optional<ScriptResult> {
        return ScriptResult{false, 0.0f};
    };
    CHECK(ApplyReceiveGoldHooks(5, 1, {absent, half_more}) == 7);  // 7.5 troncato
    CHECK(ApplyReceiveGoldHooks(5, 1, {half_more, half_more}) == 10);
    CHECK(ApplyReceiveGoldHooks(5, 1, {broken}) == 0);

    // Caso osservato in PCSX2: Anello di rubini (IRBR), che triplica il valore ricevuto.
    const ReceiveGoldHook triple = [](float value, float) -> std::optional<ScriptResult> {
        return ScriptResult{true, value * 3.0f};
    };
    cHero ringed(10149);
    for (int amount : {3, 3, 3, 3, 3, 1, 4, 3, 3, 1, 32, 15}) {  // tabellone, poi fine battaglia
        ringed.AddGold(amount, 0, {triple});
    }
    CHECK(ringed.gold() == 10371);

    // Caso osservato in PCSX2 (acquisto in negozio).
    cHero buyer(8710);
    buyer.PayShopPrice(55);
    CHECK(buyer.gold() == 8655 && buyer.dirty());
    // L'originale non limita in basso l'acquisto.
    cHero poor(10);
    poor.PayShopPrice(55);
    CHECK(poor.gold() == -45);
    cHero seller(cHero::kMaxGold - 1);
    seller.ReceiveShopPrice(55);
    CHECK(seller.gold() == cHero::kMaxGold);
    return 0;
}
