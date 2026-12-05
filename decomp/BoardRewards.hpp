// Premi delle gemme abbinate. Nomi ricostruiti (le funzioni originali non hanno nome).
// Evidenze: docs/analysis/board.md
#pragma once

#include <array>
#include <vector>

#include "cGridManager.hpp"

namespace wargstone {

// Campi di cCharacter usati dai premi (offset originali nei commenti).
struct Combatant {
    int xp = 0;                    // +0x58
    int life = 0;                  // +0x5c
    std::array<int, 4> mana{};     // +0x60, ordine: Earth, Fire, Air, Water
    std::array<int, 4> max_mana{}; // +0x70
    int gold = 0;                  // +0x80
    std::array<int, 7> skills{};   // +0x34; indici 0-3 mana, 4 teschi, 5 jolly
};

// [Letta] 0x001a5040: curva delle probabilità, prima del fattore 0,25 o 0,125.
float ChanceCurve(int skill);
// [Letta] 0x001a5168: curva dei bonus percentuali; [Verificata] nei valori usati in gioco.
float BonusCurve(int skill);

struct RewardResult {
    bool extra_turn = false;
    int wildcards = 0;  // richieste di jolly casuale (una per tipo di premio riuscito)
};

// [Verificata] 0x001acd38 per i valori (tiri di turno extra e jolly solo [Letta]), in battaglia normale, senza gli script che modificano i valori:
// premi di una linea al giocatore di turno; i teschi colpiscono l'avversario.
// chance è il secondo dado della griglia (+0x39c).
RewardResult ApplyLineRewards(const LineMatch& line, Combatant& active, Combatant& enemy, cDice& chance);

// [Ipotesi] gemma distrutta da un teschio rosso: premio di una sola gemma, senza bonus né dadi.
void ApplyExplodedGem(Gem gem, Combatant& active, Combatant& enemy);

}  // namespace wargstone
