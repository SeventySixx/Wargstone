// cGridManager (nome di classe originale, RTTI) - griglia, compatibilità, linee e gemme casuali.
// Nomi di metodi e campi ricostruiti; i nomi delle gemme vengono dagli script (GEM_*).
// Evidenze: docs/analysis/board.md
#pragma once

#include <array>
#include <cstdint>
#include <optional>
#include <utility>
#include <vector>

#include "cDice.hpp"

namespace wargstone {

enum class Gem : std::int32_t {
    Empty = 0,
    Earth = 1,
    Fire = 2,
    Air = 3,
    Water = 4,
    Skull = 5,
    Star = 6,
    Gold = 7,
    WildcardX2 = 8,
    WildcardX3 = 9,
    WildcardX4 = 10,
    WildcardX5 = 11,
    WildcardX6 = 12,
    WildcardX7 = 13,  // valore dal codice (×7); negli script non visto
    WildcardX8 = 14,  // valore dal codice (×8); negli script non visto
    RedSkull = 15,
    Unknown16 = 16,   // nome originale non trovato
    Unknown17 = 17,   // sostituisce il jolly nella modalità 5
};

constexpr bool IsMana(Gem gem) { return gem >= Gem::Earth && gem <= Gem::Water; }
// [Letta] 0x001aba90
constexpr bool IsWildcard(Gem gem) { return gem >= Gem::WildcardX2 && gem <= Gem::WildcardX8; }
// [Verificata] 0x001aba00 (nei casi delle linee osservate in gioco)
bool Compatible(Gem a, Gem b);

struct LineMatch {
    int length = 0;
    // Contatori per voce, già moltiplicati. Indici: 0-3 mana, 4 teschi, 5 oro, 6 stelle,
    // 7 teschi rossi presenti, 8 gemma 16, 9 gemma 17.
    std::array<int, 10> totals{};
    std::vector<std::pair<int, int>> red_skulls;  // posizioni (x, y)
    int multiplier = 1;
};

class cGridManager {
public:
    static constexpr int kWidth = 8;
    static constexpr int kRows = 9;  // gli script usano le righe 1-8

    // [Letta] 0x001bf008 / 0x001c16c0: qui x parte da 0 (Lua passa x+1).
    Gem at(int x, int y) const { return cells_.at(x).at(y); }
    void set(int x, int y, Gem gem) { cells_.at(x).at(y) = gem; }

    // [Verificata] 0x001abad8 e 0x001ac118 (bonus ai jolly solo [Letta]): linea di almeno 3 gemme che inizia in (x, y).
    // wildcard_bonus è la statistica 6 del personaggio (percentuale), usata solo se la linea
    // contiene un jolly. [Ipotesi] l'arrotondamento in virgola mobile coincide con la FPU PS2.
    std::optional<LineMatch> MatchLine(int x, int y, bool horizontal, float wildcard_bonus = 0.0f) const;

private:
    std::array<std::array<Gem, kRows>, kWidth> cells_{};
};

// [Letta] 0x001a84f0
Gem RandomWildcard(cDice& dice);
// [Letta] 0x001a8408 senza la sostituzione da script (0x001bb468).
Gem RandomInitialGem(cDice& dice);
// [Verificata] 0x001a8570 (soglie, modalità normale) senza la sostituzione da script. mode_five: campo +0x1c del singleton
// di 0x00165ab8 uguale a 5.
Gem RandomIncomingGem(cDice& dice, bool mode_five);

// [Letta] 0x001a8ac0: blocco 8x8 iniziale senza linee di tre. L'indice è a*8+i; la
// corrispondenza di a e i con x e y della griglia è [Ipotesi] non ricostruita.
std::array<Gem, 64> MakeInitialGems(cDice& dice);

}  // namespace wargstone
