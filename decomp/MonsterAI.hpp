// Intelligenza artificiale del mostro: pesi, valutazione del tabellone e scelta della mossa.
// Oggetto originale da 0x4c byte puntato da 0x002f5948 (0x0015c290); nessun nome di classe nell'RTTI: nomi nostri.
// Campi: pesi +0..+0x24, mossa trovata +0x28, mossa migliore +0x2c (x, y) e +0x34 (orizzontale), punteggio +0x3c,
// difficoltà +0x44.
#pragma once

#include <array>
#include <vector>

#include "cDice.hpp"
#include "cGridManager.hpp"

namespace wargstone {

// Un peso per ogni voce di LineMatch::totals.
using AiWeights = std::array<int, 10>;

// Valori del giocatore 0 usati per disturbare il punteggio ([Letta] 0x0015e920). [Ipotesi] +0x1ae e +0x1b0 sono le
// battaglie combattute e vinte (aggiustamento dinamico della difficoltà).
struct AiOpponent {
    bool controlled = false;  // flag +0x10 del giocatore 0
    int total = -1;           // personaggio +0x1ae
    int value = -1;           // personaggio +0x1b0
};

// [Letta] 0x0015c300 e 0x0015c368: pesi a inizio battaglia. `spell_costs` ha, per ogni giocatore senza controllo, i
// costi dei suoi incantesimi.
AiWeights InitAiWeights(const std::vector<std::vector<std::array<int, 4>>>& spell_costs, int difficulty, cDice& dice);

// [Letta] 0x0015e920: punteggio di una linea che inizia alla riga `y`.
int ScoreLine(const LineMatch& line, int y, const AiWeights& weights, int difficulty, const AiOpponent& opponent,
              cDice& dice);

struct BestMove {
    bool found = false;
    int x = 0;
    int y = 0;
    bool horizontal = false;  // vero: scambio con (x+1, y); falso: con (x, y+1)
    int score = -10000;       // valore restituito da EVALUATE_BOARD (0x001be7e8)
};

// [Letta] 0x0015e018: prova ogni scambio (righe 1..8, per colonne; prima quello orizzontale), somma i punteggi delle
// linee che si formano e tiene il primo massimo. Il risultato è anche la mossa che il mostro esegue (0x0015eb30).
BestMove EvaluateBoard(cGridManager grid, const AiWeights& weights, int difficulty, const AiOpponent& opponent,
                       cDice& dice, float wildcard_bonus = 0.0f);

}  // namespace wargstone
