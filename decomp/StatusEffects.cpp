// Status effects, temporary skills and resistances. Reconstructed names; see docs/public/TECHNICAL_NOTES.md.
#include <algorithm>

#include "BoardRewards.hpp"

namespace wargstone {

// [Read] 0x001647f0.
void AddStatusEffect(Combatant& combatant, ActiveEffect effect, int max_stack) {
    if (max_stack > 0) {
        int copies = 0;
        ActiveEffect* shortest = nullptr;
        int lowest = effect.duration;
        for (ActiveEffect& active : combatant.effects) {
            if (active.code != effect.code) continue;
            ++copies;
            if (active.duration < lowest) {
                lowest = active.duration;
                shortest = &active;
            }
        }
        if (copies >= max_stack) {
            // At the maximum number of copies the shortest is renewed, if it is shorter than the new one.
            if (shortest) shortest->duration = effect.duration;
            return;
        }
    }
    combatant.effects.push_back(std::move(effect));
}

// [Read] 0x00164318 and 0x001a0f50: zero or negative duration = permanent.
void StartTurn(Combatant& combatant, Combatant& enemy, int turn_number) {
    std::erase_if(combatant.effects,
                  [](ActiveEffect& effect) { return effect.duration > 0 && --effect.duration == 0; });
    combatant.spells_allowed = true;
    // [Read] 0x00164318: at the start of a turn the positive cooldowns of the OPPONENT go down by one (the record with
    // index 0 if it is player 1's turn, otherwise record 1), not those of whoever is starting.
    for (int& wait : enemy.spell_cooldown) {
        if (wait > 0) --wait;
    }
    RunHooks(HookKind::StartTurn, turn_number, 0, combatant, enemy);
}

// [Read] 0x001a7120 case 3 with 25 added by 0x001bd2f8; it matches the observed maxima.
int BaseMaxMana(int skill) { return 25 + (skill + 1) / 2; }

// [Read] 0x001bd2f8 (ADD_TEMP_SKILL).
void AddTempSkill(Combatant& combatant, int index, int amount) {
    const bool mana = index >= 0 && index < 4;
    const int skill = Skill(combatant, index);
    const int morale = Skill(combatant, 6);
    const int extra = mana ? combatant.max_mana[index] - BaseMaxMana(skill) : 0;
    combatant.skill_bonus.at(index) += std::min(amount, 999 - skill);
    if (mana) {
        combatant.max_mana[index] = BaseMaxMana(Skill(combatant, index)) + extra;
        combatant.mana[index] = std::min(combatant.mana[index], combatant.max_mana[index]);
    }
    const int new_morale = Skill(combatant, 6);
    if (new_morale != morale) {
        const int delta = new_morale * 3 / 2 - morale * 3 / 2;
        combatant.life = std::min(combatant.life + delta, combatant.max_life);
        combatant.max_life += delta;
    }
}

// [Read] cCharacter::vf09, type 0x12: modifiers, then temporary resistance and Morale / 20.
int Resistance(Combatant& combatant, int element, int base) {
    const int value = RunHooks(HookKind::QueryResistance, base, element, combatant, combatant);
    return value + combatant.resistance.at(element) + Skill(combatant, 6) / 20;
}

}  // namespace wargstone
