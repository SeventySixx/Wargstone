// Premi delle gemme abbinate. Nomi ricostruiti (le funzioni originali non hanno nome).
// Evidenze: docs/analysis/board.md
#pragma once

#include <array>
#include <functional>
#include <string>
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
    QueryResistance,  // OnQueryResistance (0x12), element = indice del mana
    // Eventi: il risultato è ignorato. value = numero del turno per StartTurn.
    StartTurn,   // OnStartTurn (4)
    ExtraTurn,   // OnExtraTurn (8)
    Match4,      // OnMatch4 (9)
    Match5,      // OnMatch5 (0x0a)
    StartBattle,     // OnStartBattle (1)
    Victory,         // OnVictory (2)
    Defeat,          // OnDefeat (3)
    CastSpell,       // OnCastSpell (6), owner = chi lancia
    EnemyCastSpell,  // OnEnemyCastSpell (7), owner = chi subisce, other = chi lancia
};

// Un effetto o oggetto attivo. run restituisce il nuovo valore e può modificare i combattenti.
struct Hook {
    HookKind kind;
    std::function<int(int value, int element, Combatant& owner, Combatant& other)> run;
};

// Effetto di stato attivo (record del giocatore +0x58: coppie indice, durata).
struct ActiveEffect {
    std::string code;
    int duration = 0;  // turni rimasti; zero o meno = permanente
    std::vector<Hook> hooks;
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
    // Nell'ordine di cCharacter::vf09 (0x00186348): prima gli effetti, poi gli oggetti 0-3, poi `hooks` (compagni, e
    // gli oggetti di chi non usa le caselle).
    std::array<std::string, 4> items;  // +0x88: testa, corpo, arma, vario
    std::array<std::vector<Hook>, 4> item_hooks;
    std::vector<Hook> hooks;
    std::string id;                    // GET_CHARACTER_ID
    std::vector<std::string> types;    // tipi del mostro (CHECK_TYPE); vuoto per l'eroe
    std::array<int, 7> skill_bonus{};  // record +0x68, ADD_TEMP_SKILL
    std::array<int, 4> resistance{};   // record +0x94, ADD_TEMP_RESISTANCE
    std::vector<ActiveEffect> effects;  // i loro gestori precedono quelli degli oggetti
    bool spells_allowed = true;         // record +0x14
    // Incantesimi (decomp/Spells.hpp): codici in ordine di slot (+0x28), tempi di attesa base (+0x38, dal campo
    // `cooldown` dell'XML) e correnti (+0x48), resistenze agli incantesimi per elemento (+0x84: base del personaggio
    // +0x98, gestori, temporanea e morale / 20, ricalcolate da 0x001634e0; GameData::StartBattleStats).
    std::vector<std::string> spells;
    // Elenco +0xd0 (voci da 12 byte, codice a +0): [Verificato in gioco] gli incantesimi che l'eroe ha appreso; uno slot
    // che non vi compare costa di più (SpellCost). Il campo +8 delle voci non è modellato (tutte 0 nell'eroe).
    std::vector<std::string> learned_spells;
    std::vector<int> spell_cooldown_base, spell_cooldown;
    std::array<int, 4> spell_resistance{};
    std::array<int, 4> base_resistance{};  // personaggio +0x98, base di spell_resistance
    // Premi di un mostro (cMonster +0xc4..+0xd0): esperienza minima e massima, oro minimo e massimo.
    int min_xp = 0, max_xp = 0, min_gold = 0, max_gold = 0;
    // Record +0x10 ([Letta] 0x001ab6d8, 0x001be8f8): diverso da 0 per l'eroe, 0 per i mostri
    // ([Verificato] sul bonus: l'eroe lo riceve, il mostro no). Significato esatto [Da chiarire].
    bool is_character = false;
};

// Effetti di stato (decomp/StatusEffects.cpp).
void AddStatusEffect(Combatant& combatant, ActiveEffect effect, int max_stack);
// Inizio del turno di combatant: scadono gli effetti, poi OnStartTurn.
void StartTurn(Combatant& combatant, Combatant& enemy, int turn_number);
int BaseMaxMana(int skill);
void AddTempSkill(Combatant& combatant, int index, int amount);
int Resistance(Combatant& combatant, int element, int base = 0);

// [Letta] 0x00186348: applica in ordine i gestori di un tipo. Un tipo già in esecuzione non
// viene richiamato ([Letta] per gli oggetti, 0x00199948; [Ipotesi] per gli effetti).
int RunHooks(HookKind kind, int value, int element, Combatant& owner, Combatant& other);
// [Letta] 0x00186348 (fine di vf09): dopo effetti e oggetti, per i soli eventi StartBattle, Victory, Defeat,
// StartTurn, Match4 e Match5 si richiamano le funzioni dello script globale di battaglia impostato da
// QUEST_BATTLE_CUSTOM. Vuoto = nessuno script. Non è lo stato originale (stringhe a 0x002fa190), ma l'equivalente.
void SetBattleScriptHooks(std::vector<Hook> hooks);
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
    // Il «+N» mostrato da 0x001acd38 per le voci 0-6 (indici di LineMatch::totals); per i teschi il danno.
    std::array<int, 7> shown{};
};

// [Verificata] 0x001acd38 per i valori (tiri di turno extra e jolly solo [Letta]), in battaglia normale, senza gli script che modificano i valori:
// premi di una linea al giocatore di turno; i teschi colpiscono l'avversario.
// chance è il secondo dado della griglia (+0x39c).
// [Letta] 0x001ab6d8: alla quinta risoluzione consecutiva con linee (contatore +0x3ac, azzerato quando
// non ce ne sono più) il giocatore di turno riceve 100 punti esperienza, modificati da OnReceiveXP.
// Solo se ha il campo +0x10 ([Verificato]: eroe sì, mostro no) e se il flag globale 0x002f90a2 è attivo:
// [Letta] è il flag della partita di combattimento (battaglia); con le partite a oggetti e a incantesimi, dove è
// spento, la quinta risoluzione fa altro (0x00153708, 0x0012d1a8), non ricostruito. Qui assunto attivo
// ([Verificato] indirettamente: il bonus di 100 XP si è visto in battaglia).
constexpr int kConsecutiveBonusStep = 5;
constexpr int kConsecutiveBonusXp = 100;
void ApplyConsecutiveBonus(Combatant& active, Combatant& enemy);


// Indicatori del cGridManager che gli script possono spegnere.
struct RewardFlags {
    bool wildcard_chance = true;    // +0x384
    bool extra_turn_chance = true;  // +0x385
    bool multipliers = true;        // +0x386
    bool illegal_move_damage = true;  // +0x38b
    bool long_lines = true;           // +0x389 (SET_45_PATTERN_ENABLED, [Letta] 0x001c1500): eventi e turno extra delle linee da 4 e 5
};

// [Letta] 0x001a8dd8: uno scambio che non forma linee costa al giocatore di turno kIllegalMoveDamage danni, se
// l'indicatore +0x38b è attivo (SET_ILLEGAL_MOVE_DAMAGE_ENABLED). Il danno passa da `vf08` (0x001867f0): OnGiveDamage
// (che con sorgente = bersaglio non agisce, 0x001b65d0) e poi OnReceiveDamage di chi muove. Restituisce il valore
// mostrato ("-%d", dopo OnGiveDamage); la vita cala del valore dopo OnReceiveDamage, senza scendere sotto 0.
constexpr int kIllegalMoveDamage = 5;
int ApplyIllegalMovePenalty(Combatant& mover, const RewardFlags& flags = {});

// extra_turn_pending: turno extra già ottenuto (+0x2e), il tiro non lo notifica di nuovo.
RewardResult ApplyLineRewards(const LineMatch& line, Combatant& active, Combatant& enemy, cDice& chance,
                              const RewardFlags& flags = {}, bool extra_turn_pending = false);

// [Letto] 0x001acd38 (voce 7): gemma distrutta da un teschio rosso, premio di una sola gemma, senza bonus né dadi.
// Restituisce il «+N» da mostrare, per voce come in RewardResult::shown.
std::array<int, 7> ApplyExplodedGem(Gem gem, Combatant& active, Combatant& enemy);

// Il premio di una gemma esplosa e la sua cella, per le scritte sul tabellone.
struct ExplodedGain {
    int x, y;
    std::array<int, 7> shown;
};
// [Letta] 0x001acd38 e 0x001ac2d8: esplosione dei teschi rossi di una linea già premiata. matches = linee del passo.
void ResolveExplosion(cGridManager& grid, const std::vector<std::pair<int, int>>& red_skulls,
                      const std::vector<Match>& matches, Combatant& active, Combatant& enemy,
                      std::vector<ExplodedGain>* gains = nullptr);

}  // namespace wargstone
