// Effetti di stato, abilità temporanee e resistenze. Nomi ricostruiti; vedi docs/analysis/board.md.
#include <algorithm>

#include "BoardRewards.hpp"

namespace wargstone {

// [Letta] 0x001647f0.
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
            // Al massimo delle copie si rinnova la più breve, se è più breve di quella nuova.
            if (shortest) shortest->duration = effect.duration;
            return;
        }
    }
    combatant.effects.push_back(std::move(effect));
}

// [Letta] 0x00164318 e 0x001a0f50: durata zero o negativa = permanente.
void StartTurn(Combatant& combatant, Combatant& enemy, int turn_number) {
    std::erase_if(combatant.effects,
                  [](ActiveEffect& effect) { return effect.duration > 0 && --effect.duration == 0; });
    combatant.spells_allowed = true;
    // [Letta] 0x00164318: a inizio turno scendono di uno i tempi di attesa positivi dell'AVVERSARIO (il record
    // con indice 0 se tocca al giocatore 1, altrimenti il record 1), non quelli di chi inizia.
    for (int& wait : enemy.spell_cooldown) {
        if (wait > 0) --wait;
    }
    RunHooks(HookKind::StartTurn, turn_number, 0, combatant, enemy);
}

// [Letta] 0x001a7120 caso 3 con 25 aggiunti da 0x001bd2f8; coincide con i massimi osservati.
int BaseMaxMana(int skill) { return 25 + (skill + 1) / 2; }

// [Letta] 0x001bd2f8 (ADD_TEMP_SKILL).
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

// [Letta] cCharacter::vf09, tipo 0x12: modificatori, poi resistenza temporanea e Morale / 20.
int Resistance(Combatant& combatant, int element, int base) {
    const int value = RunHooks(HookKind::QueryResistance, base, element, combatant, combatant);
    return value + combatant.resistance.at(element) + Skill(combatant, 6) / 20;
}

}  // namespace wargstone
