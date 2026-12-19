#include "BoardRewards.hpp"

#include <algorithm>

namespace wargstone {

float ChanceCurve(int skill) {
    const float value = static_cast<float>(skill);
    if (skill < 5) return value * 3.0f;
    if (skill < 10) return (value - 4.0f) * 2.0f + 12.0f;
    if (skill < 25) return (value - 9.0f) + 22.0f;
    if (skill < 45) return (value - 24.0f) * 0.5f + 37.0f;
    if (skill < 100) return (value - 44.0f) * 0.2f + 47.0f;
    if (skill < 200) return (value - 99.0f) * 0.1f + 58.0f;
    return (value - 199.0f) * 0.01f + 68.0f;
}

float BonusCurve(int skill) {
    const float value = static_cast<float>(skill);
    if (skill < 5) return value * 5.0f;
    if (skill < 10) return (value - 4.0f) * 4.0f + 20.0f;
    if (skill < 15) return (value - 9.0f) * 3.0f + 40.0f;
    if (skill < 25) return (value - 14.0f) * 2.0f + 55.0f;
    return (value - 24.0f) + 75.0f;
}

namespace {

constexpr int kCap = 99999;
// Entries of LineMatch::totals.
constexpr int kSkulls = 4, kGold = 5, kStars = 6;

void Give(int kind, int value, Combatant& active, Combatant& enemy) {
    if (kind < 4) {
        GiveMana(active, kind, value);
    } else if (kind == kSkulls) {
        DealDamage(active, enemy, value);
    } else if (kind == kGold) {
        const int gold = RunHooks(HookKind::ReceiveGold, value, 0, active, enemy);
        active.gold = std::min(active.gold + gold, kCap);
    } else {
        const int xp = RunHooks(HookKind::ReceiveXp, value, 0, active, enemy);
        active.xp = std::min(active.xp + xp, kCap);
    }
}

std::vector<Hook>& BattleScriptHooks() {
    static thread_local std::vector<Hook> hooks;
    return hooks;
}

}  // namespace

void SetBattleScriptHooks(std::vector<Hook> hooks) { BattleScriptHooks() = std::move(hooks); }

int RunHooks(HookKind kind, int value, int element, Combatant& owner, Combatant& other) {
    static thread_local unsigned running = 0;
    const unsigned bit = 1u << static_cast<unsigned>(kind);
    if (running & bit) return value;
    // [Read] 0x001b65d0: OnGiveDamage is not called if source and target coincide (no similar check in OnReceiveDamage,
    // 0x001b7380).
    if (kind == HookKind::GiveDamage && &owner == &other) return value;
    running |= bit;
    // Copy: a script can add or remove effects while the list is being walked.
    std::vector<Hook> hooks;
    for (const ActiveEffect& effect : owner.effects) {
        hooks.insert(hooks.end(), effect.hooks.begin(), effect.hooks.end());
    }
    for (const std::vector<Hook>& item : owner.item_hooks) hooks.insert(hooks.end(), item.begin(), item.end());
    hooks.insert(hooks.end(), owner.hooks.begin(), owner.hooks.end());
    // The global script acts after the items and is the only one that does not belong to the character.
    switch (kind) {
        case HookKind::StartBattle: case HookKind::Victory: case HookKind::Defeat:
        case HookKind::StartTurn: case HookKind::Match4: case HookKind::Match5:
            hooks.insert(hooks.end(), BattleScriptHooks().begin(), BattleScriptHooks().end());
            break;
        default:
            break;
    }
    for (const Hook& hook : hooks) {
        if (hook.kind == kind) value = hook.run(value, element, owner, other);
    }
    running &= ~bit;
    return value;
}

int Skill(Combatant& combatant, int index) {
    const int value = RunHooks(HookKind::QuerySkill, combatant.skills[index], index, combatant, combatant);
    return std::min(value + combatant.skill_bonus[index], 999);
}

void GiveMana(Combatant& combatant, int element, int amount) {
    amount = RunHooks(HookKind::ReceiveMana, amount, element, combatant, combatant);
    combatant.mana[element] = std::min(combatant.mana[element] + amount, combatant.max_mana[element]);
}

void DealDamage(Combatant& attacker, Combatant& target, int amount) {
    amount = RunHooks(HookKind::GiveDamage, amount, 0, attacker, target);
    amount = RunHooks(HookKind::ReceiveDamage, amount, 0, target, attacker);
    target.life = std::max(target.life - amount, 0);
}

RewardResult ApplyLineRewards(const LineMatch& line, Combatant& active, Combatant& enemy, cDice& chance,
                              const RewardFlags& flags, bool extra_turn_pending) {
    RewardResult result;
    const auto extra_turn = [&] {
        result.extra_turn = true;
        RunHooks(HookKind::ExtraTurn, 0, 0, active, enemy);
    };
    // [Read] 0x001ac2d8: the events of the long lines come before the rewards.
    if (flags.long_lines && line.length >= 4) {
        RunHooks(line.length == 4 ? HookKind::Match4 : HookKind::Match5, 0, 0, active, enemy);
        extra_turn();
    }
    // Order of the calls from 0x001ac2d8 to 0x001acd38, one per entry of totals (0-6 with reward and thresholds from
    // the skill; 7, 8 and 9 without reward and with thresholds 0). [Verified] in game: with a red skull (entry 7) the
    // chance die is rolled two more times. A roll with threshold 0 never succeeds.
    for (const int kind : {0, 1, 2, 3, kGold, kStars, kSkulls, 7, 8, 9}) {
        int value = line.totals[kind];
        if (value < 1) continue;
        if (kind > kStars) {
            if (flags.extra_turn_chance) chance.Roll(1, 100);
            if (flags.wildcard_chance && line.length < 5) chance.Roll(1, 100);
            continue;
        }
        // Percentage bonus: the skill of the type for mana, skill 4 for skulls.
        if (kind <= kSkulls && flags.multipliers) {
            const float factor = (BonusCurve(Skill(active, kind)) + 100.0f) / 100.0f;
            if (factor != 1.0f) value = static_cast<int>(factor * static_cast<float>(value) + 0.99f);
        }
        const int life = enemy.life;
        Give(kind, value, active, enemy);
        // [Hypothesis] for skulls: the life taken from the opponent (the game shows the value given by +0x44).
        result.shown[static_cast<std::size_t>(kind)] = kind == kSkulls ? life - enemy.life : value;
        // Two rolls for every rewarded type: extra turn, then wildcard (only lines shorter than 5).
        const float base = ChanceCurve(Skill(active, kind));
        // [Read] 0x001ad228..0x001ad308: with the flag off the die is not rolled.
        if (flags.extra_turn_chance && chance.Roll(1, 100) < static_cast<int>(base * 0.25f) &&
            !result.extra_turn && !extra_turn_pending) {
            extra_turn();
        }
        if (flags.wildcard_chance && line.length < 5 && chance.Roll(1, 100) < static_cast<int>(base * 0.125f)) ++result.wildcards;
    }
    return result;
}

void ApplyConsecutiveBonus(Combatant& active, Combatant& enemy) {
    if (!active.is_character) return;
    const int xp = RunHooks(HookKind::ReceiveXp, kConsecutiveBonusXp, 0, active, enemy);
    active.xp = std::min(active.xp + xp, kCap);
}

int ApplyIllegalMovePenalty(Combatant& mover, const RewardFlags& flags) {
    if (!flags.illegal_move_damage) return 0;
    const int shown = RunHooks(HookKind::GiveDamage, kIllegalMoveDamage, 0, mover, mover);
    const int taken = RunHooks(HookKind::ReceiveDamage, shown, 0, mover, mover);
    mover.life = std::max(mover.life - taken, 0);
    return shown;
}

void ResolveExplosion(cGridManager& grid, const std::vector<std::pair<int, int>>& red_skulls,
                      const std::vector<Match>& matches, Combatant& active, Combatant& enemy,
                      std::vector<ExplodedGain>* gains) {
    if (red_skulls.empty()) return;
    for (const cGridManager::Caught& caught : grid.Blast(red_skulls, matches)) {
        const std::array<int, 7> shown = ApplyExplodedGem(caught.gem, active, enemy);
        if (gains) gains->push_back({caught.x, caught.y, shown});
        if (caught.gem == Gem::RedSkull) {
            ResolveExplosion(grid, {{caught.x, caught.y}}, matches, active, enemy, gains);
        }
    }
}

std::array<int, 7> ApplyExplodedGem(Gem gem, Combatant& active, Combatant& enemy) {
    std::array<int, 7> shown{};
    int kind = -1, value = 1;
    if (IsMana(gem)) {
        kind = static_cast<int>(gem) - 1;
    } else if (gem == Gem::Skull || gem == Gem::RedSkull) {
        kind = kSkulls;
        if (gem == Gem::RedSkull) value = 5;
    } else if (gem == Gem::Gold || gem == Gem::Star) {
        kind = gem == Gem::Gold ? kGold : kStars;
    }
    if (kind < 0) return shown;
    const int life = enemy.life;
    Give(kind, value, active, enemy);
    // As for the lines: for skulls, the life taken from the opponent.
    shown[static_cast<std::size_t>(kind)] = kind == kSkulls ? life - enemy.life : value;
    return shown;
}

}  // namespace wargstone
