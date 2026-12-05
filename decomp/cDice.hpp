// cDice (nome di classe originale, RTTI): generatore casuale del gioco.
// Nomi di metodi e campi ricostruiti. Evidenze: docs/analysis/board.md
#pragma once

#include <cstdint>
#include <random>

namespace wargstone {

class cDice {
public:
    // [Letta] 0x002a8d28: semina identica a init_genrand di MT19937. Il gioco ricava il seme
    // da ora e clock (0x002a8eb8), non ricostruito.
    explicit cDice(std::uint32_t seed) : engine_(seed) {}

    // [Letta] 0x002085e0: uscita di MT19937 ridotta ai 16 bit bassi.
    // Il ramo senza stato MT (puntatore nullo) non è ricostruito.
    std::uint32_t Next() { return engine_() & 0xFFFFu; }

    // [Letta] 0x00208548 con 0x00208460: intero fra i due estremi, inclusi.
    int Roll(int a, int b);

    // [Verificata] 0x00208460: conversione di un valore a 16 bit in 1..sides.
    static int Face(std::uint32_t value, int sides);

private:
    std::mt19937 engine_;
};

}  // namespace wargstone
