// Premi delle gemme abbinate. Nomi ricostruiti (le funzioni originali non hanno nome).
// Evidenze: docs/analysis/board.md
#pragma once

#include <array>
#include <functional>
#include <vector>

#include "cGridManager.hpp"

namespace wargstone {

struct Combatant;

// Funzioni degli script che modificano un valore; fra parentesi il tipo passato a vf09.
// [Letta] la corrispondenza, dalle stringhe usate in 0x001b65d0-0x001b7d38.
enum class HookKind {
    QuerySkill,     // OnQuerySkill (5), element = indice dell'abilità
    ReceiveDamage,  // OnReceiveDamage (0x0b), owner = bersaglio, other = attaccante
    GiveDamage,     // OnGiveDamage (0x0c), owner = attaccante, other = bersaglio
    ReceiveMana,    // OnReceiveMana (0x0d), element = 0-3
    ReceiveXp,      // OnReceiveXP (0x0f)
    ReceiveGold,    // OnReceiveGold (0x10)
};

// Un effetto o oggetto attivo. run restituisce il nuovo valore e può modificare i combattenti.
struct Hook {
    HookKind kind;
    std::function<int(int value, int element, Combatant& owner, Combatant& other)> run;
};

// Campi di cCharacter usati dai premi (offset originali nei commenti).
struct Combatant {
    int index = 0;                 // +0x30, indice passato agli script
    int xp = 0;                    // +0x58
    int life = 0;                  // +0x5c
    int max_life = 0;              // +0x50
    int level = 0;                 // +0x54
    std::array<int, 4> mana{};     // +0x60, ordine: Earth, Fire, Air, Water
    std::array<int, 4> max_mana{}; // +0x70
    int gold = 0;                  // +0x80
    std::array<int, 7> skills{};   // +0x34; indici 0-3 mana, 4 teschi, 5 jolly
    // Nell'ordine di cCharacter::vf09 (0x00186348): prima gli effetti, poi gli oggetti 0-3.
    std::vector<Hook> hooks;
};

// [Letta] 0x00186348: applica in ordine i gestori di un tipo. Un tipo già in esecuzione non
// viene richiamato ([Letta] per gli oggetti, 0x00199948; [Ipotesi] per gli effetti).
int RunHooks(HookKind kind, int value, int element, Combatant& owner, Combatant& other);
// [Letta] 0x001868e0: abilità dopo i modificatori, al massimo 999.
int Skill(Combatant& combatant, int index);
// [Letta] come ADD_MANA_* (0x001bce78): modificatori, somma, limite al massimo.
void GiveMana(Combatant& combatant, int element, int amount);
// [Letta] 0x001867f0 e 0x00186e48: modificatori dell'attaccante, poi del bersaglio.
void DealDamage(Combatant& attacker, Combatant& target, int amount);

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
