// Movimenti delle gemme (cGemMovementManager), a 50 fotogrammi al secondo.
#include <cstdio>
#include <cstdlib>

#include "cGemMovement.hpp"

using namespace wargstone;

#define CHECK(condition) \
    do { \
        if (!(condition)) { std::printf("riga %d: %s\n", __LINE__, #condition); std::exit(1); } \
    } while (0)

int main() {
    constexpr float kFrame = 0.02f;
    cGemMovementManager manager;

    // Caduta di due celle con accelerazione 900: il primo fotogramma sta fermo, poi scende senza superare l'arrivo.
    manager.AddGravity(3, 2, 4, 0.0f);
    CHECK(manager.Offset(3, 4).y == -100);
    CHECK(manager.Update(kFrame).empty() && manager.Offset(3, 4).y == -100);
    int frames = 1, landed = 0, last = -100;
    while (manager.Busy()) {
        for (const GemEvent& event : manager.Update(kFrame)) landed += event.kind == GemEventKind::Landed;
        const int y = manager.Offset(3, 4).y;
        CHECK(y >= last && y <= 0);
        last = y;
        CHECK(++frames < 100);
    }
    CHECK(landed == 1 && frames == 25);

    // Scambio: un solo evento, all'arrivo, da chi ha `commit`.
    manager.AddSwap(1, 5, 2, 5, true);
    manager.AddSwap(2, 5, 1, 5, false);
    frames = 0;
    int swaps = 0;
    while (manager.Busy()) {
        for (const GemEvent& event : manager.Update(kFrame)) {
            CHECK(event.kind == GemEventKind::Swap && event.column == 1 && event.other_column == 2);
            ++swaps;
        }
        CHECK(++frames < 100);
    }
    CHECK(swaps == 1 && (frames == 10 || frames == 11));

    // Mossa non valida: arriva nella cella vicina, prosegue di poco, torna; mezzo secondo, nessun evento.
    manager.AddIllegal(1, 5, 2, 5);
    frames = 0;
    bool there = false;
    while (manager.Busy()) {
        CHECK(manager.Update(kFrame).empty());
        there = there || manager.Offset(2, 5).x > 0;
        CHECK(++frames < 100);
    }
    CHECK(there && (frames == 25 || frames == 26));

    // Prosciugamana: esce dal basso e libera la cella.
    manager.AddManaDrain(0, 1, 0.5f, 3, -2);
    frames = 0;
    int drained = 0;
    while (manager.Busy()) {
        for (const GemEvent& event : manager.Update(kFrame)) drained += event.kind == GemEventKind::Drain;
        CHECK(++frames < 1000);
    }
    CHECK(drained == 1);
    std::printf("movimenti delle gemme: tutto bene\n");
    return 0;
}
