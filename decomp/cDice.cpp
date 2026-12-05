#include "cDice.hpp"

#include <algorithm>

namespace wargstone {

int cDice::Face(std::uint32_t value, int sides) {
    // Moltiplicazione e divisione senza segno a 32 bit, poi limite agli estremi.
    const int face = static_cast<int>(value * static_cast<std::uint32_t>(sides) / 0xFFFFu) + 1;
    return std::min(std::max(face, 1), sides);
}

int cDice::Roll(int a, int b) {
    const int low = std::min(a, b);
    const int sides = std::max(a, b) - low + 1;
    return low - 1 + Face(Next(), sides);
}

}  // namespace wargstone
