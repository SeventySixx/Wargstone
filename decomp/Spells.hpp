// Spells: data (Assets/Spells/*.xml), casting conditions, cost, opponent's resistance, cooldowns and hooks.
// Reconstruction of 0x0015ebb8 (monster's choice), 0x0015ee90 (monster's cast), 0x001135d8 (player's cast), 0x001c1020
// (IS_SPELL_CASTABLE), 0x001c0aa8 (HANDLE_SPELL_COST), 0x001658f8 (resistance), 0x001a0850 (hooks), 0x001a0948 (cost
// surcharge), 0x001b58c8 (call of CastSpell). See docs/public/TECHNICAL_NOTES.md. The spell record in memory is 0x30 bytes: +0
// code, +0x10 costs (earth, fire, air, water, short), +0x18 target type, +0x1c score, +0x20 masks, +0x24 keys, +0x28
// cooldown. [Verified] by reading the table in PCSX2 against the XML files.
#pragma once

#include <array>
#include <functional>
#include <map>
#include <string>

#include "BoardRewards.hpp"
#include "cDice.hpp"

namespace wargstone {

// Values of +0x18 ([Verified] on STHR, SDIV, SCHG: grid = 3, none = 0, row = 2). [Hypothesis] that column is 1.
enum class SpellInput : int { None = 0, Column = 1, Row = 2, Grid = 3 };

struct Spell {
    std::string code;
    std::array<int, 4> cost{};  // earth, fire, air, water (order of Combatant::mana)
    SpellInput input = SpellInput::None;
    int cooldown = 0;
    int score = 0;  // Learn/score, +0x1c: difficulty of the study
    int masks = 0, keys = 0;  // Learn/masks and keys, +0x20 and +0x24
};

class SpellTable {
public:
    // Reads an Assets/Spells/XXXX.xml file (binary XML, UTF-16LE strings after 8 + the first u32).
    bool LoadXml(const std::string& bytes);
    bool LoadXmlFile(const std::string& path);
    void Add(Spell spell) { spells_[spell.code] = std::move(spell); }
    const Spell* Find(const std::string& code) const;

private:
    std::map<std::string, Spell> spells_;
};

// [Read] 0x001a0948: for characters with control (record +0x10) the cost of each element grows by half (truncated) when
// the spell does not appear in the character's list (+0xd0, 12-byte entries) or the entry has field +8 different from 0
// ([Unclear] the meaning of the list).
std::array<int, 4> SurchargedCost(const std::array<int, 4>& cost);

// [Read] 0x001a0948 and 0x00113a28; [Verified in game, 2026-12-07] cost of a cast: for characters with control, if the
// code is not among the learned spells (+0xd0) the record's cost grows by half (truncated). It is the cost used both
// for the check (0x001135d8, IS_SPELL_CASTABLE) and for the payment (0x00113a28 subtracts the costs of the increased
// copy). The other characters use the record's cost.
std::array<int, 4> SpellCost(const Combatant& caster, const Spell& spell);

// [Read] 0x001c1020, 0x001135d8, 0x0015ebb8: all the available mana covers the cost and the block +0x14 is off.
bool CanPay(const Combatant& caster, const std::array<int, 4>& cost);

// [Read] 0x001135d8: the player can cast the slot if the cooldown is zero, has the mana and the block is off. The other
// conditions (grid state 3, turn, flags +0x10/+0x11/+0x12) belong to the caller.
bool CanCastSlot(const Combatant& caster, const Spell& spell, int slot, bool surcharge);

// [Read] 0x001658f8: the opponent resists element i (the first with cost > 0, resistance > 0 and roll 1..100 <=
// resistance). Returns the index + 1, 0 if nobody resists. The rolls are consumed in order only for the elements with
// positive cost and resistance (the condition short-circuits the roll).
int ResistedElement(const Combatant& opponent, const Spell& spell, cDice& dice);

// [Read] 0x001c0aa8 and 0x0015ee90: subtracts the cost from each mana, without going below 0. Direct write (no
// OnReceiveMana handler), between the calls 0x001626e0 and 0x00162770 [Unclear: probably an interface update].
void PayCost(Combatant& caster, const std::array<int, 4>& cost);

// [Read] 0x001a0850: OnCastSpell of the caster, then OnEnemyCastSpell of every opponent (type 7, owner the opponent,
// other = the caster).
void RunCastHooks(Combatant& caster, std::vector<Combatant*>& enemies);

struct CastOutcome {
    bool resisted = false;
    int element = 0;       // element that resisted (1..4), 0 if none
    bool paid_by_cast = false;
};

// [Read] 0x0015ee90 (monster's cast, and otherwise the same for the player: same form as 0x001a07e8):
//  1. resistance roll of the opponent; if they resist the script is not run;
//  2. otherwise `cast` runs CastSpell (which with HANDLE_SPELL_COST pays the cost and returns true);
//  3. if the cost was not paid by the script it is paid here;
//  4. if the slot has a base cooldown > 0, the current one becomes base + 1;
//  5. OnCastSpell and OnEnemyCastSpell.
CastOutcome CastSlot(Combatant& caster, Combatant& opponent, std::vector<Combatant*>& enemies, const Spell& spell,
                     int slot, cDice& resist_dice, const std::function<bool()>& cast);

// [Read] 0x0015ebb8: monster's choice. `difficulty` is field +0x44 of the game object: with 0 the monster considers a
// slot only with a roll 1..100 >= 50, with 1 with a roll >= 25, with other values without a roll. For each slot (in
// order) are needed: block off, enough mana (without surcharge), non-positive cooldown, the roll and `should_cast`
// (ShouldAICastSpell of the script). Returns the chosen slot or -1.
int ChooseMonsterSpell(const Combatant& caster, const SpellTable& table, int difficulty, cDice& dice,
                       const std::function<bool(const Spell&)>& should_cast);

}  // namespace wargstone
