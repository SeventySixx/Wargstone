#include "cGridManager.hpp"

namespace wargstone {

bool Compatible(Gem a, Gem b) {
    if (a == Gem::Empty || b == Gem::Empty) {
        return false;
    }
    if (a == b || (a == Gem::Skull && b == Gem::RedSkull) || (a == Gem::RedSkull && b == Gem::Skull)) {
        return true;
    }
    return (IsWildcard(a) && IsMana(b)) || (IsWildcard(b) && IsMana(a));
}

namespace {

// [Letta] tabella di salto a 0x002e2250.
void Accumulate(Gem gem, int x, int y, LineMatch& match, bool& has_wildcard) {
    const auto value = static_cast<int>(gem);
    if (IsWildcard(gem)) {
        has_wildcard = true;
        match.multiplier *= value - 6;  // 8..14 -> ×2..×8
    } else if (IsMana(gem) || gem == Gem::Skull) {
        ++match.totals[value - 1];
    } else if (gem == Gem::Gold) {
        ++match.totals[5];
    } else if (gem == Gem::Star) {
        ++match.totals[6];
    } else if (gem == Gem::RedSkull) {
        match.totals[4] += 5;
        ++match.totals[7];
        match.red_skulls.emplace_back(x, y);
    } else if (gem == Gem::Unknown16) {
        ++match.totals[8];
    } else if (gem == Gem::Unknown17) {
        ++match.totals[9];
    }
}

}  // namespace

std::optional<LineMatch> cGridManager::MatchLine(int x, int y, bool horizontal, float wildcard_bonus) const {
    const int dx = horizontal ? 1 : 0;
    const int dy = horizontal ? 0 : 1;
    const int available = horizontal ? kWidth - x : kRows - y;
    const Gem first = at(x, y);

    // Una linea che inizia con jolly prende come riferimento la prima gemma non jolly.
    Gem reference = first;
    for (int i = 1; IsWildcard(first) && IsWildcard(reference) && i < available; ++i) {
        reference = at(x + i * dx, y + i * dy);
    }
    if (IsWildcard(first) && !IsMana(reference)) {
        return std::nullopt;
    }
    // La linea è già contata se la cella precedente è compatibile.
    if (x - dx >= 0 && y - dy >= 0 && Compatible(at(x - dx, y - dy), reference)) {
        return std::nullopt;
    }
    int length = 1;
    while (length < available && length < 8 && Compatible(at(x + length * dx, y + length * dy), reference)) {
        ++length;
    }
    if (length < 3) {
        return std::nullopt;
    }

    LineMatch match;
    match.length = length;
    bool has_wildcard = false;
    for (int i = 0; i < length; ++i) {
        Accumulate(at(x + i * dx, y + i * dy), x + i * dx, y + i * dy, match, has_wildcard);
    }
    if (has_wildcard) {
        const float scaled = (wildcard_bonus + 100.0f) / 100.0f * static_cast<float>(match.multiplier);
        match.multiplier = static_cast<int>(scaled + 0.99f);
    }
    for (int& total : match.totals) {
        total *= match.multiplier;
    }
    return match;
}

Gem RandomWildcard(cDice& dice) {
    const int roll = dice.Roll(1, 100);
    if (roll < 26) return Gem::WildcardX2;
    if (roll < 56) return Gem::WildcardX3;
    if (roll < 76) return Gem::WildcardX4;
    if (roll < 88) return Gem::WildcardX5;
    if (roll < 96) return Gem::WildcardX6;
    return roll < 99 ? Gem::WildcardX7 : Gem::WildcardX8;
}

namespace {

// Soglie comuni a riempimento iniziale e gemme in arrivo, per estrazioni sotto 99.
Gem CommonGem(int roll) {
    if (roll < 15) return Gem::Earth;
    if (roll < 29) return Gem::Fire;
    if (roll < 43) return Gem::Air;
    if (roll < 57) return Gem::Water;
    if (roll < 71) return Gem::Skull;
    return roll < 85 ? Gem::Gold : Gem::Star;
}

}  // namespace

Gem RandomInitialGem(cDice& dice) {
    const int roll = dice.Roll(1, 99);
    return roll < 99 ? CommonGem(roll) : Gem::RedSkull;
}

Gem RandomIncomingGem(cDice& dice, bool mode_five) {
    const int roll = dice.Roll(1, mode_five ? 102 : 101);
    if (roll < 99) return CommonGem(roll);
    if (roll < 100) return Gem::RedSkull;
    return mode_five ? Gem::Unknown17 : RandomWildcard(dice);
}

std::array<Gem, 64> MakeInitialGems(cDice& dice) {
    std::array<Gem, 64> gems{};
    for (int i = 0; i < 8; ++i) {
        for (int a = 0; a < 8; ++a) {
            gems[a * 8 + i] = RandomInitialGem(dice);
        }
    }
    // Una terna provoca una nuova estrazione della sua prima gemma, poi il controllo riparte.
    const auto reroll_along_a = [&] {
        for (int i = 0; i < 8; ++i) {
            for (int a = 0; a < 6; ++a) {
                const int index = a * 8 + i;
                if (Compatible(gems[index], gems[index + 8]) && Compatible(gems[index], gems[index + 16])) {
                    gems[index] = RandomInitialGem(dice);
                    return true;
                }
            }
        }
        return false;
    };
    // Lungo i l'originale scorre prima la posizione di partenza, poi la linea; si ferma alla prima terna
    // trovata e il controllo riparte dalla direzione precedente.
    const auto reroll_along_i = [&] {
        for (int start = 0; start < 6; ++start) {
            for (int a = 0; a < 8; ++a) {
                const int index = a * 8 + start;
                if (Compatible(gems[index], gems[index + 1]) && Compatible(gems[index], gems[index + 2])) {
                    gems[index] = RandomInitialGem(dice);
                    return true;
                }
            }
        }
        return false;
    };
    do {
        while (reroll_along_a()) {
        }
    } while (reroll_along_i());
    return gems;
}

}  // namespace wargstone
