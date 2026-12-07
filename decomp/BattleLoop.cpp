#include "BattleLoop.hpp"

#include <cstdlib>

#include "GameData.hpp"

namespace wargstone {

namespace {

const char* Name(int player) { return player == 0 ? "Eroe" : "Mostro"; }

}  // namespace

BattleLoop::BattleLoop(ScriptHost& scripts, const SpellTable& spells, Combatant& hero, Combatant& monster,
                       std::uint32_t seed, int difficulty)
    : scripts_(scripts),
      spells_(spells),
      combatants_{&hero, &monster},
      grid_dice_(seed),
      chance_dice_(seed + 1),
      resist_dice_(seed + 2),
      ai_dice_(seed + 3),
      reward_dice_(seed + 5),
      difficulty_(difficulty) {
    battle_.grid = &grid_;
    battle_.grid_dice = &grid_dice_;
    battle_.chance_dice = &chance_dice_;
    battle_.combatants = {&hero, &monster};
    scripts_.SetBattle(&battle_);
    // [Letta] 0x001be7e8: ogni EVALUATE_BOARD rifà la valutazione del tabellone.
    scripts_.SetBoardEvaluator([this] {
        const AiOpponent opponent{combatants_[0]->is_character};
        return EvaluateBoard(grid_, weights_, difficulty_, opponent, ai_dice_, BonusCurve(Skill(Active(), 5))).score;
    });
}

BattleLoop::~BattleLoop() {
    scripts_.SetBattle(nullptr);
    scripts_.SetBoardEvaluator({});
}

void BattleLoop::ToScripts() {
    battle_.current = turns_.order.empty() ? 0 : turns_.Current();
    battle_.extra_turn = turns_.extra_turn;
    battle_.game_over = turns_.game_over;
    battle_.missed_turns.clear();
    for (std::size_t p = 0; p < turns_.missed.size(); ++p) battle_.missed_turns[static_cast<int>(p)] = turns_.missed[p];
}

void BattleLoop::FromScripts() {
    turns_.extra_turn = battle_.extra_turn;
    for (const auto& [player, count] : battle_.missed_turns) {
        if (player >= 0 && player < static_cast<int>(turns_.missed.size())) turns_.missed[player] = count;
    }
}

void BattleLoop::Report() {
    for (int p = 0; p < 2; ++p) {
        const int life = combatants_[p]->life;
        if (life != shown_life_[p]) {
            Log(std::string(Name(p)) + ": vita " + std::to_string(shown_life_[p]) + " -> " + std::to_string(life));
            shown_life_[p] = life;
        }
    }
}

void BattleLoop::Fall() {
    // [Ipotesi] la coda è rigenerata prima di ogni caduta (0x001a8d50, chiamata da 0x001a92a0 e 0x001aa438).
    IncomingGems incoming = MakeIncomingGems(grid_dice_);
    grid_.Settle(incoming);
}

void BattleLoop::Start() {
    const std::array<Gem, 64> initial = MakeInitialGems(grid_dice_);
    IncomingGems incoming{};
    for (std::size_t i = 0; i < initial.size(); ++i) incoming[i] = initial[i];
    grid_.Settle(incoming);

    std::vector<std::vector<std::array<int, 4>>> costs;
    for (const Combatant* combatant : combatants_) {
        if (combatant->is_character) continue;
        costs.emplace_back();
        for (const std::string& code : combatant->spells) {
            if (const Spell* spell = spells_.Find(code)) costs.back().push_back(spell->cost);
        }
    }
    weights_ = InitAiWeights(costs, difficulty_, ai_dice_);

    players_.clear();
    for (int p = 0; p < 2; ++p) {
        Combatant& c = *combatants_[p];
        players_.push_back({&c, p, c.is_character, c.is_character, true});
        shown_life_[p] = c.life;
    }
    turns_ = {};
    finished_ = false;
    reward_ = {};
    battle_gold_ = combatants_[0]->gold;
    battle_xp_ = combatants_[0]->xp;
    // [Ipotesi] OnStartBattle nell'ordine dei giocatori, prima di scegliere chi inizia.
    ToScripts();
    for (int p = 0; p < 2; ++p) RunHooks(HookKind::StartBattle, 0, 0, *combatants_[p], *combatants_[1 - p]);
    turns_.Begin(players_);
    // Il primo passaggio dei turni (round 0) non cambia giocatore e non esegue OnStartTurn.
    turns_.EndTurn(players_, [](int, int) {});
    ToScripts();
    Report();
    CheckOver();
    Log(std::string("Inizia: ") + Name(turns_.Current()));
    Finish();
}

void BattleLoop::Finish() {
    if (!Over() || finished_) return;
    finished_ = true;
    Combatant& hero = *combatants_[0];
    Combatant& monster = *combatants_[1];
    ToScripts();
    // [Letta] 0x00164e30: OnVictory per chi è vivo, OnDefeat per chi è morto.
    for (int p = 0; p < 2; ++p) {
        const HookKind kind = players_[p].alive ? HookKind::Victory : HookKind::Defeat;
        RunHooks(kind, 0, 0, *combatants_[p], *combatants_[1 - p]);
    }
    reward_ = GiveVictoryReward(hero, monster, players_[0].alive, difficulty_, 0, reward_dice_);
    battle_gold_ = hero.gold - battle_gold_ - reward_.gold - reward_.bonus_gold;
    battle_xp_ = hero.xp - battle_xp_ - reward_.xp - reward_.bonus_xp;
}

bool BattleLoop::CheckOver() {
    turns_.MarkDead(players_);
    if (!turns_.game_over && turns_.CheckGameOver(players_)) battle_.game_over = true;
    return turns_.game_over;
}

bool BattleLoop::CanCast(int slot) {
    Combatant& caster = Active();
    if (Over() || slot < 0 || slot >= static_cast<int>(caster.spells.size())) return false;
    const Spell* spell = spells_.Find(caster.spells[slot]);
    return spell && CanCastSlot(caster, *spell, slot, caster.is_character) &&
           scripts_.IsCastSpellLegal(spell->code, caster, Other());
}

Action BattleLoop::Suggest() {
    ToScripts();
    Combatant& active = Active();
    Combatant& other = Other();
    Action action;
    // [Letta] 0x001aa1d8: prima la scelta dell'incantesimo, poi la mossa.
    action.slot = ChooseMonsterSpell(active, spells_, difficulty_, ai_dice_, [&](const Spell& spell) {
        return scripts_.ShouldAICastSpell(spell.code, active, other) != 0;
    });
    if (action.slot >= 0 && CanCast(action.slot)) {
        action.input0 = scripts_.input_data(0);
        action.input1 = scripts_.input_data(1);
        return action;
    }
    action.slot = -1;
    const AiOpponent opponent{combatants_[0]->is_character};
    const BestMove best =
        EvaluateBoard(grid_, weights_, difficulty_, opponent, ai_dice_, BonusCurve(Skill(active, 5)));
    action.x1 = best.x + 1;
    action.y1 = best.y;
    action.x2 = action.x1 + (best.horizontal ? 1 : 0);
    action.y2 = action.y1 + (best.horizontal ? 0 : 1);
    return action;
}

bool BattleLoop::Play(const Action& action) {
    if (Over()) return false;
    const int player = turns_.Current();
    ToScripts();
    consecutive_ = 0;
    if (action.slot >= 0) {
        if (!CanCast(action.slot)) return false;
        Combatant& caster = Active();
        Combatant& other = Other();
        const Spell& spell = *spells_.Find(caster.spells[action.slot]);
        scripts_.SetInputData(0, action.input0);
        scripts_.SetInputData(1, action.input1);
        Log(std::string(Name(player)) + " lancia " + spell.code);
        std::vector<Combatant*> enemies{&other};
        const std::array<int, 4> cost = SpellCost(caster, spell);
        const CastOutcome outcome = CastSlot(caster, other, enemies, spell, action.slot, resist_dice_, [&] {
            return scripts_.CastSpell(spell.code, caster, other, cost);
        });
        if (outcome.resisted) Log("Incantesimo contrastato");
        FromScripts();
        Report();
        Fall();
    } else {
        const int x1 = action.x1 - 1, x2 = action.x2 - 1, y1 = action.y1, y2 = action.y2;
        const auto inside = [](int x, int y) { return x >= 0 && x < cGridManager::kWidth && y >= 1 && y < cGridManager::kRows; };
        if (!inside(x1, y1) || !inside(x2, y2) || std::abs(x1 - x2) + std::abs(y1 - y2) != 1) return false;
        // Nei messaggi prima la riga, poi la colonna.
        Log(std::string(Name(player)) + " scambia (" + std::to_string(action.y1) + "," + std::to_string(action.x1) +
            ") con (" + std::to_string(action.y2) + "," + std::to_string(action.x2) + ")");
        if (grid_.IsLegalMove(x1, y1, x2, y2)) {
            grid_.Swap(x1, y1, x2, y2);
        } else {  // le gemme tornano al loro posto e il turno passa
            const int damage = ApplyIllegalMovePenalty(Active(), battle_.flags);
            Log("Mossa illecita: -" + std::to_string(damage));
            Report();
        }
    }
    Resolve();
    Finish();
    return true;
}

void BattleLoop::ResolveMatches(const std::vector<Match>& matches) {
    Combatant& active = Active();
    Combatant& other = Other();
    std::vector<Gem> exploded;
    grid_.RemoveMatches(matches, grid_dice_, &exploded, battle_.flags.long_lines);
    for (const Match& match : matches) {
        grid_.ClearMatchCells(match);
        const bool pending = battle_.extra_turn;
        const RewardResult reward =
            ApplyLineRewards(match.line, active, other, chance_dice_, battle_.flags, pending);
        if (reward.extra_turn && !pending) {
            Log("Turno extra");
            battle_.extra_turn = true;
        }
        for (int k = 0; k < reward.wildcards; ++k) grid_.PlaceChanceWildcard(match, grid_dice_);
    }
    for (const Gem gem : exploded) ApplyExplodedGem(gem, active, other);
    if (++consecutive_ == kConsecutiveBonusStep) ApplyConsecutiveBonus(active, other);
}

void BattleLoop::Drain() {
    // [Letta] 0x001a9e78: senza mosse possibili tutti perdono il mana e il tabellone viene rifatto.
    Log("Nessuna mossa possibile: mana azzerato, nuovo tabellone");
    for (Combatant* combatant : combatants_) combatant->mana = {};
    grid_ = {};
    const std::array<Gem, 64> initial = MakeInitialGems(grid_dice_);
    IncomingGems incoming{};
    for (std::size_t i = 0; i < initial.size(); ++i) incoming[i] = initial[i];
    grid_.Settle(incoming);
}

void BattleLoop::Resolve() {
    while (!Over()) {
        const auto matches = grid_.FindMatches(BonusCurve(Skill(Active(), 5)));
        if (!matches.empty()) {
            ResolveMatches(matches);
            Report();
            Fall();
            continue;
        }
        consecutive_ = 0;
        FromScripts();
        if (CheckOver()) break;
        const int before = turns_.Current();
        const ResolutionEnd end = FinishResolution(
            turns_, players_,
            [this](int player, int round) {
                ToScripts();
                battle_.current = player;
                StartTurn(*combatants_[player], *combatants_[1 - player], round);
                FromScripts();
            },
            1, grid_.HasLegalMove());
        ToScripts();
        for (Combatant* combatant : combatants_) RefreshResistance(*combatant);
        Report();
        if (end.state == BoardState::Refill) {
            Drain();
            continue;
        }
        if (!Over() && turns_.Current() == before) Log(std::string(Name(before)) + " muove ancora");
        break;
    }
}

}  // namespace wargstone
