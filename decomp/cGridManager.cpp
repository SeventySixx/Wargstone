#include "cGridManager.hpp"

#include <string>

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

std::vector<Match> cGridManager::FindMatches(float wildcard_bonus) const {
    std::vector<Match> matches;
    for (int y = 1; y < kRows; ++y) {
        for (int x = 0; x < kWidth; ++x) {
            for (const bool horizontal : {true, false}) {
                if (const auto line = MatchLine(x, y, horizontal, wildcard_bonus)) {
                    matches.push_back({x, y, horizontal, *line});
                }
            }
        }
    }
    return matches;
}

bool cGridManager::IsLegalMove(int x1, int y1, int x2, int y2) const {
    cGridManager swapped = *this;
    swapped.Swap(x1, y1, x2, y2);
    return !swapped.FindMatches().empty();
}

bool cGridManager::HasLegalMove() const {
    for (int y = 1; y < kRows; ++y) {
        for (int x = 0; x < kWidth; ++x) {
            if ((x + 1 < kWidth && IsLegalMove(x, y, x + 1, y)) ||
                (y + 1 < kRows && IsLegalMove(x, y, x, y + 1))) {
                return true;
            }
        }
    }
    return false;
}

void cGridManager::ClearMatchCells(const Match& match) {
    for (int i = 0; i < match.line.length; ++i) {
        const int x = match.x + (match.horizontal ? i : 0), y = match.y + (match.horizontal ? 0 : i);
        // Il jolly delle linee da 5 è piazzato dopo la pulizia ([Letta] 0x001a84f0): non va toccato.
        if (i == 2 && match.line.length >= 5 && IsWildcard(at(x, y))) continue;
        set(x, y, Gem::Empty);
    }
}

void cGridManager::ClearLine(const Match& match, cDice& dice, bool long_lines) {
    const int dx = match.horizontal ? 1 : 0;
    const int dy = match.horizontal ? 0 : 1;
    for (int i = 0; i < match.line.length; ++i) set(match.x + i * dx, match.y + i * dy, Gem::Empty);
    if (long_lines && match.line.length >= 5) set(match.x + 2 * dx, match.y + 2 * dy, RandomWildcard(dice));
}

std::vector<cGridManager::Caught> cGridManager::Blast(const std::vector<std::pair<int, int>>& red_skulls,
                                                      const std::vector<Match>& matches) {
    Marks matched{};
    for (const Match& match : matches) {
        for (int i = 0; i < match.line.length; ++i) {
            matched[match.x + (match.horizontal ? i : 0)][match.y + (match.horizontal ? 0 : i)] = true;
        }
    }
    std::vector<Caught> caught;
    for (const auto& [cx, cy] : red_skulls) {
        for (int y = cy - 1; y <= cy + 1; ++y) {
            for (int x = cx - 1; x <= cx + 1; ++x) {
                if (x < 0 || x >= kWidth || y < 1 || y >= kRows || matched[x][y] || at(x, y) == Gem::Empty) continue;
                caught.push_back({x, y, at(x, y)});
                set(x, y, Gem::Empty);
            }
        }
    }
    return caught;
}

bool cGridManager::PlaceChanceWildcard(const Match& match, cDice& dice) {
    const int half = match.line.length / 2;
    const int x = match.x + (match.horizontal ? half : 0);
    const int y = match.y + (match.horizontal ? 0 : half);
    if (at(x, y) != Gem::Empty) return false;
    set(x, y, RandomWildcard(dice));
    return true;
}

bool cGridManager::RemoveMatches(const std::vector<Match>& matches, cDice& dice, std::vector<Gem>* exploded,
                                 bool long_lines) {
    Marks matched{};
    for (const Match& match : matches) {
        for (int i = 0; i < match.line.length; ++i) {
            matched[match.x + (match.horizontal ? i : 0)][match.y + (match.horizontal ? 0 : i)] = true;
        }
    }
    bool extra_turn = false;
    for (const Match& match : matches) {
        const int dx = match.horizontal ? 1 : 0;
        const int dy = match.horizontal ? 0 : 1;
        for (int i = 0; i < match.line.length; ++i) {
            set(match.x + i * dx, match.y + i * dy, Gem::Empty);
        }
        if (long_lines && match.line.length >= 5) {
            set(match.x + 2 * dx, match.y + 2 * dy, RandomWildcard(dice));
        }
        Explode(match.line.red_skulls, matched, exploded);
        extra_turn = extra_turn || (long_lines && match.line.length >= 4);
    }
    return extra_turn;
}

void cGridManager::Explode(const std::vector<std::pair<int, int>>& red_skulls, const Marks& matched,
                           std::vector<Gem>* exploded) {
    // Prima si svuotano tutte le celle raggiunte, poi esplodono i teschi rossi fra quelle.
    std::vector<std::pair<int, int>> caught;
    for (const auto& [cx, cy] : red_skulls) {
        for (int y = cy - 1; y <= cy + 1; ++y) {
            for (int x = cx - 1; x <= cx + 1; ++x) {
                if (x < 0 || x >= kWidth || y < 1 || y >= kRows || matched[x][y] || at(x, y) == Gem::Empty) {
                    continue;
                }
                if (at(x, y) == Gem::RedSkull) {
                    caught.emplace_back(x, y);
                }
                if (exploded) {
                    exploded->push_back(at(x, y));
                }
                set(x, y, Gem::Empty);
            }
        }
    }
    for (const auto& position : caught) {
        Explode({position}, matched, exploded);
    }
}

void cGridManager::Settle(IncomingGems& incoming) {
    // Un giro per ogni gemma entrata: compatta verso il basso, poi riempie la riga 0.
    for (bool changed = true; changed;) {
        changed = false;
        for (int x = 0; x < kWidth; ++x) {
            auto& column = cells_[x];
            int target = kRows - 1;
            for (int y = kRows - 1; y >= 0; --y) {
                if (column[y] != Gem::Empty) {
                    if (y != target) {
                        column[target] = column[y];
                        column[y] = Gem::Empty;
                        changed = true;
                    }
                    --target;
                }
            }
            // target >= 0 significa meno di 9 gemme; ne servono 8 (righe 1-8).
            if (target >= 1 && column[0] == Gem::Empty) {
                column[0] = incoming[x * 8 + 7];
                for (int i = 7; i > 0; --i) {
                    incoming[x * 8 + i] = incoming[x * 8 + i - 1];
                }
                changed = changed || column[0] != Gem::Empty;
            }
        }
    }
}

Match cGridManager::SingleGem(int x, int y) const {
    Match match{x, y, true, {}};
    match.line.length = 1;
    bool has_wildcard = false;
    Accumulate(at(x, y), x, y, match.line, has_wildcard);
    match.line.multiplier = 1;  // un jolly distrutto da solo non ha effetto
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

GemSource& CurrentGemSource() {
    static GemSource source;
    return source;
}

void SetGemSource(GemSource source) { CurrentGemSource() = std::move(source); }

Gem RandomInitialGem(cDice& dice) {
    if (CurrentGemSource()) {
        if (const int custom = CurrentGemSource()(true); custom >= 0) return static_cast<Gem>(custom);
    }
    const int roll = dice.Roll(1, 99);
    return roll < 99 ? CommonGem(roll) : Gem::RedSkull;
}

Gem RandomIncomingGem(cDice& dice, bool mode_five) {
    if (CurrentGemSource()) {
        if (const int custom = CurrentGemSource()(false); custom >= 0) return static_cast<Gem>(custom);
    }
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

IncomingGems MakeIncomingGems(cDice& dice, bool mode_five) {
    IncomingGems gems{};
    for (int i = 0; i < 8; ++i) {
        for (int x = 0; x < 8; ++x) {
            gems[x * 8 + i] = RandomIncomingGem(dice, mode_five);
        }
    }
    return gems;
}

Gem cGridManager::GemFromTutorialChar(char c) {
    switch (c) {
        case '*': return Gem::Star;
        case '2': return Gem::WildcardX2;
        case '3': return Gem::WildcardX3;
        case '4': return Gem::WildcardX4;
        case '5': return Gem::WildcardX5;
        case '6': return Gem::WildcardX6;
        case '7': return Gem::WildcardX7;
        case '8': return Gem::WildcardX8;
        case 'B': return Gem::Water;
        case 'G': return Gem::Earth;
        case 'O': return Gem::Gold;
        case 'R': return Gem::Fire;
        case 'S': return Gem::Skull;
        case 'X': return Gem::RedSkull;
        case 'Y': return Gem::Air;
        default: return Gem::Empty;
    }
}

void cGridManager::SetTutorialRow(int index, const std::string& text) {
    for (int x = 0; x < kWidth; ++x) {
        const char c = x < static_cast<int>(text.size()) ? text[x] : '\0';
        set(x, index + 1, GemFromTutorialChar(c));
    }
}

}  // namespace wargstone
