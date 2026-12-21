// Rewards of the matched gems. Reconstructed names (the original functions have none).
// Evidence: docs/public/TECHNICAL_NOTES.md
#pragma once

#include <array>
#include <functional>
#include <string>
#include <vector>

#include "cGridManager.hpp"

namespace wargstone {

struct Combatant;

// Script functions that modify a value; in brackets the type passed to vf09.
// [Read] the correspondence, from the strings used in 0x001b65d0-0x001b7d38.
enum class HookKind {
    QuerySkill,     // OnQuerySkill (5), element = skill index
    ReceiveDamage,  // OnReceiveDamage (0x0b), owner = target, other = attacker
    GiveDamage,     // OnGiveDamage (0x0c), owner = attacker, other = target
    ReceiveMana,    // OnReceiveMana (0x0d), element = 0-3
    ReceiveXp,      // OnReceiveXP (0x0f)
    ReceiveGold,    // OnReceiveGold (0x10)
    QueryResistance,  // OnQueryResistance (0x12), element = mana index
    // Events: the result is ignored. value = turn number for StartTurn.
    StartTurn,   // OnStartTurn (4)
    ExtraTurn,   // OnExtraTurn (8)
    Match4,      // OnMatch4 (9)
    Match5,      // OnMatch5 (0x0a)
    StartBattle,     // OnStartBattle (1)
    Victory,         // OnVictory (2)
    Defeat,          // OnDefeat (3)
    CastSpell,       // OnCastSpell (6), owner = caster
    EnemyCastSpell,  // OnEnemyCastSpell (7), owner = who is hit, other = caster
};

// An active effect or item. run returns the new value and may modify the fighters.
struct Hook {
    HookKind kind;
    std::function<int(int value, int element, Combatant& owner, Combatant& other)> run;
};

// Active status effect (player record +0x58: pairs of index, duration).
struct ActiveEffect {
    std::string code;
    int duration = 0;  // turns left; zero or less = permanent
    std::vector<Hook> hooks;
};

// Fields of cCharacter used by the rewards (original offsets in the comments).
struct Combatant {
    int index = 0;                 // +0x30, index passed to the scripts
    int xp = 0;                    // +0x58
    int life = 0;                  // +0x5c
    int max_life = 0;              // +0x50
    int level = 0;                 // +0x54
    std::array<int, 4> mana{};     // +0x60, order: Earth, Fire, Air, Water
    std::array<int, 4> max_mana{}; // +0x70
    int gold = 0;                  // +0x80
    std::array<int, 7> skills{};   // +0x34; indices 0-3 mana, 4 skulls, 5 wildcards
    // In the order of cCharacter::vf09 (0x00186348): first the effects, then items 0-3, then `hooks` (companions, and
    // the items of whoever does not use the slots).
    std::array<std::string, 4> items;  // +0x88: head, body, weapon, misc
    std::array<std::vector<Hook>, 4> item_hooks;
    std::vector<Hook> hooks;
    std::string id;                    // GET_CHARACTER_ID
    std::vector<std::string> types;    // monster types (CHECK_TYPE); empty for the hero
    std::array<int, 7> skill_bonus{};  // record +0x68, ADD_TEMP_SKILL
    std::array<int, 4> resistance{};   // record +0x94, ADD_TEMP_RESISTANCE
    std::vector<ActiveEffect> effects;  // their handlers come before those of the items
    bool spells_allowed = true;         // record +0x14
    // Spells (decomp/Spells.hpp): codes in slot order (+0x28), base cooldowns (+0x38, from the XML field `cooldown`)
    // and current ones (+0x48), spell resistances by element (+0x84: the character's base +0x98, handlers, temporary
    // and morale / 20, recomputed by 0x001634e0; GameData::StartBattleStats).
    std::vector<std::string> spells;
    // List +0xd0 (12-byte entries, code at +0): [Verified in game] the spells the hero has learned; a slot that is not
    // in it costs more (SpellCost). Field +8 of the entries is not modelled (all 0 in the hero).
    std::vector<std::string> learned_spells;
    std::vector<int> spell_cooldown_base, spell_cooldown;
    std::array<int, 4> spell_resistance{};
    std::array<int, 4> base_resistance{};  // character +0x98, base of spell_resistance
    // Rewards of a monster (cMonster +0xc4..+0xd0): minimum and maximum experience, minimum and maximum gold.
    int min_xp = 0, max_xp = 0, min_gold = 0, max_gold = 0;
    // Record +0x10 ([Read] 0x001ab6d8, 0x001be8f8): non-zero for the hero, 0 for monsters
    // ([Verified] on the bonus: the hero receives it, the monster does not). Exact meaning [Unclear].
    bool is_character = false;
};

// Status effects (decomp/StatusEffects.cpp).
void AddStatusEffect(Combatant& combatant, ActiveEffect effect, int max_stack);
// Start of combatant's turn: effects expire, then OnStartTurn.
void StartTurn(Combatant& combatant, Combatant& enemy, int turn_number);
int BaseMaxMana(int skill);
void AddTempSkill(Combatant& combatant, int index, int amount);
int Resistance(Combatant& combatant, int element, int base = 0);

// [Read] 0x00186348: applies the handlers of one type in order. A type already running is not called again ([Read] for
// items, 0x00199948; [Hypothesis] for effects).
int RunHooks(HookKind kind, int value, int element, Combatant& owner, Combatant& other);
// [Read] 0x00186348 (end of vf09): after effects and items, for the events StartBattle, Victory, Defeat, StartTurn,
// Match4 and Match5 only, the functions of the global battle script set by QUEST_BATTLE_CUSTOM are called. Empty = no
// script. It is not the original state (strings at 0x002fa190), but the equivalent.
void SetBattleScriptHooks(std::vector<Hook> hooks);
// [Read] 0x001868e0: skill after the modifiers, at most 999.
int Skill(Combatant& combatant, int index);
// [Read] as ADD_MANA_* (0x001bce78): modifiers, sum, cap at the maximum.
void GiveMana(Combatant& combatant, int element, int amount);
// [Read] 0x001867f0 and 0x00186e48: the attacker's modifiers, then the target's.
void DealDamage(Combatant& attacker, Combatant& target, int amount);

// [Read] 0x001a5040: probability curve, before the 0.25 or 0.125 factor.
float ChanceCurve(int skill);
// [Read] 0x001a5168: curve of the percentage bonuses; [Verified] in the values used in game.
float BonusCurve(int skill);

struct RewardResult {
    bool extra_turn = false;
    int wildcards = 0;  // random wildcard requests (one per successful reward type)
    // The "+N" shown by 0x001acd38 for entries 0-6 (indices of LineMatch::totals); for skulls the damage.
    std::array<int, 7> shown{};
};

// [Verified] 0x001acd38 for the values (extra turn and wildcard rolls only [Read]), in a normal battle, without the
// scripts that modify the values:
// rewards of one line to the player on turn; skulls hit the opponent.
// chance is the grid's second die (+0x39c).
// [Read] 0x001ab6d8: at the fifth consecutive resolution with lines (counter +0x3ac, reset when there are no more) the
// player on turn receives 100 experience points, modified by OnReceiveXP. Only if they have field +0x10 ([Verified]:
// hero yes, monster no) and if the global flag 0x002f90a2 is set:
// [Read] it is the flag of a combat game (battle); in the item and spell games, where it is off, the fifth resolution
// does something else (0x00153708, 0x0012d1a8), not reconstructed. Assumed set here ([Verified] indirectly: the 100 XP
// bonus was seen in battle).
constexpr int kConsecutiveBonusStep = 5;
constexpr int kConsecutiveBonusXp = 100;
void ApplyConsecutiveBonus(Combatant& active, Combatant& enemy);


// Flags of cGridManager that scripts can turn off.
struct RewardFlags {
    bool wildcard_chance = true;    // +0x384
    bool extra_turn_chance = true;  // +0x385
    bool multipliers = true;        // +0x386
    bool illegal_move_damage = true;  // +0x38b
    bool long_lines = true;           // +0x389 (SET_45_PATTERN_ENABLED, [Read] 0x001c1500): events and extra turn of the lines of 4 and 5
};

// [Read] 0x001a8dd8: a swap that forms no lines costs the player on turn kIllegalMoveDamage damage, if flag +0x38b is
// set (SET_ILLEGAL_MOVE_DAMAGE_ENABLED). The damage goes through `vf08` (0x001867f0): OnGiveDamage (which with source =
// target does not act, 0x001b65d0) and then the mover's OnReceiveDamage. Returns the value shown ("-%d", after
// OnGiveDamage); life drops by the value after OnReceiveDamage, not below 0.
constexpr int kIllegalMoveDamage = 5;
int ApplyIllegalMovePenalty(Combatant& mover, const RewardFlags& flags = {});

// extra_turn_pending: extra turn already obtained (+0x2e), the roll does not notify it again.
RewardResult ApplyLineRewards(const LineMatch& line, Combatant& active, Combatant& enemy, cDice& chance,
                              const RewardFlags& flags = {}, bool extra_turn_pending = false);

// [Read] 0x001acd38 (entry 7): gem destroyed by a red skull, reward of a single gem, with no bonus or dice. Returns the
// "+N" to show, per entry as in RewardResult::shown.
std::array<int, 7> ApplyExplodedGem(Gem gem, Combatant& active, Combatant& enemy);

// The reward of an exploded gem and its cell, for the texts on the board.
struct ExplodedGain {
    int x, y;
    std::array<int, 7> shown;
};
// [Read] 0x001acd38 and 0x001ac2d8: explosion of the red skulls of an already rewarded line. matches = lines of the
// step.
void ResolveExplosion(cGridManager& grid, const std::vector<std::pair<int, int>>& red_skulls,
                      const std::vector<Match>& matches, Combatant& active, Combatant& enemy,
                      std::vector<ExplodedGain>* gains = nullptr);

}  // namespace wargstone
