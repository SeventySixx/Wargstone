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

// [Letta] 0x001a8d50: la coda è rigenerata a ogni scambio o incantesimo (0x001a92a0) e alla fine di ogni caduta
// (0x001aa438).
void BattleLoop::Refill() { queue_ = MakeIncomingGems(grid_dice_); }

void BattleLoop::Fall() {
    grid_.Settle(queue_);
    Refill();
    Step(BattleStep::Fallen);
}

void BattleLoop::NewBoard() {
    const std::array<Gem, 64> initial = MakeInitialGems(grid_dice_);
    IncomingGems incoming{};
    for (std::size_t i = 0; i < initial.size(); ++i) incoming[i] = initial[i];
    grid_ = {};
    grid_.Settle(incoming);
    Refill();
    Step(BattleStep::Fallen);
}

// [Letta] fine della preparazione (0x00166268): giocatori e OnStartBattle (0x001636d8), pesi del mostro (0x0015c368),
// tabellone (0x001a8ac0), chi inizia (0x00183e90), inizio turno del primo (0x00184070).
void BattleLoop::Start(int starter) {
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
    ToScripts();
    for (int p = 0; p < 2; ++p) RunHooks(HookKind::StartBattle, 0, 0, *combatants_[p], *combatants_[1 - p]);

    std::vector<std::vector<std::array<int, 4>>> costs;
    for (const Combatant* combatant : combatants_) {
        if (combatant->is_character) continue;
        costs.emplace_back();
        for (const std::string& code : combatant->spells) {
            if (const Spell* spell = spells_.Find(code)) costs.back().push_back(spell->cost);
        }
    }
    weights_ = InitAiWeights(costs, difficulty_, ai_dice_);
    NewBoard();

    turns_.Begin(players_);
    if (starter >= 0) turns_.order = {starter, 1 - starter};  // porting: sfida a due
    // [Letta] 0x00184070: il primo turno è il numero 0.
    turns_.round = 0;
    turns_.position = 0;
    ToScripts();
    const int first = turns_.Current();
    StartTurn(*combatants_[first], *combatants_[1 - first], 0);
    FromScripts();
    // La risoluzione del tabellone iniziale chiama il passaggio del turno, che al round 0 non cambia giocatore.
    turns_.EndTurn(players_, [](int, int) {});
    ToScripts();
    Report();
    CheckOver();
    Log(std::string("Inizia: ") + Name(turns_.Current()));
    Finish();
    Step(BattleStep::Settled);
}

void BattleLoop::Resume(const cGridManager& grid, const TurnOrder& turns, const std::vector<Participant>& players,
                        const RewardFlags& flags) {
    grid_ = grid;
    turns_ = turns;
    players_ = players;
    for (int p = 0; p < 2; ++p) {
        players_[p].combatant = combatants_[p];
        shown_life_[p] = combatants_[p]->life;
    }
    battle_.flags = flags;
    finished_ = false;
    battle_gold_ = combatants_[0]->gold;
    battle_xp_ = combatants_[0]->xp;
    ToScripts();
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
    return spell && CanCastSlot(caster, *spell, slot, SpellCost(caster, *spell) != spell->cost) &&
           scripts_.IsCastSpellLegal(spell->code, caster, Other());
}

BestMove BattleLoop::Hint() {
    Combatant& active = Active();
    std::vector<std::vector<std::array<int, 4>>> costs(1);
    for (const std::string& code : active.spells) {
        if (const Spell* spell = spells_.Find(code)) costs.back().push_back(spell->cost);
    }
    cDice dice(1);  // a parte: alla difficoltà 2 la valutazione non tira, i pesi sì
    const AiWeights weights = InitAiWeights(costs, 2, dice);
    return EvaluateBoard(grid_, weights, 2, AiOpponent{Other().is_character}, dice, BonusCurve(Skill(active, 5)));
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

void BattleLoop::Pass() {
    if (Over()) return;
    ToScripts();
    consecutive_ = 0;
    Log(std::string(Name(turns_.Current())) + ": tempo scaduto");
    // [Verificato in gioco] 0x00110060: 5 danni, come per una mossa illecita ma senza l'indicatore che la spegne.
    RewardFlags flags = battle_.flags;
    flags.illegal_move_damage = true;
    ApplyIllegalMovePenalty(Active(), flags);
    Report();
    Resolve();
    Finish();
    Step(BattleStep::Settled);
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
        // [Letta] 0x001634e0 ricalcola le resistenze ogni 1000 millisecondi circa: al lancio sono quelle correnti.
        RefreshResistance(other);
        const std::array<int, 4> cost = SpellCost(caster, spell);
        const CastOutcome outcome = CastSlot(caster, other, enemies, spell, action.slot, resist_dice_, [&] {
            return scripts_.CastSpell(spell.code, caster, other, cost);
        });
        if (outcome.resisted) {
            resisted_element_ = outcome.element;
            Log("Incantesimo contrastato");
        }
        FromScripts();
        Report();
        Step(BattleStep::Cast);
        Refill();
        Fall();
    } else {
        const int x1 = action.x1 - 1, x2 = action.x2 - 1, y1 = action.y1, y2 = action.y2;
        const auto inside = [](int x, int y) { return x >= 0 && x < cGridManager::kWidth && y >= 1 && y < cGridManager::kRows; };
        if (!inside(x1, y1) || !inside(x2, y2) || std::abs(x1 - x2) + std::abs(y1 - y2) != 1) return false;
        // Nei messaggi prima la riga, poi la colonna.
        Log(std::string(Name(player)) + " scambia (" + std::to_string(action.y1) + "," + std::to_string(action.x1) +
            ") con (" + std::to_string(action.y2) + "," + std::to_string(action.x2) + ")");
        Refill();
        if (grid_.IsLegalMove(x1, y1, x2, y2)) {
            grid_.Swap(x1, y1, x2, y2);
            Step(BattleStep::Swapped);
        } else {  // le gemme tornano al loro posto e il turno passa
            const int damage = ApplyIllegalMovePenalty(Active(), battle_.flags);
            Log("Mossa illecita: -" + std::to_string(damage));
            Report();
            Step(BattleStep::Refused);
        }
        // [Verificata] dopo lo scambio c'è sempre un giro di caduta (0x001aa438), che anche senza nulla da far cadere
        // rigenera la coda.
        Fall();
    }
    Resolve();
    Finish();
    Step(BattleStep::Settled);
    return true;
}

void BattleLoop::ResolveMatches(const std::vector<Match>& matches) {
    Combatant& active = Active();
    Combatant& other = Other();
    gains_.clear();
    for (const Match& match : matches) {
        grid_.ClearLine(match, grid_dice_, battle_.flags.long_lines);
        const bool pending = battle_.extra_turn;
        const RewardResult reward =
            ApplyLineRewards(match.line, active, other, chance_dice_, battle_.flags, pending);
        LineGain gain{{}, reward.shown};
        for (int i = 0; i < match.line.length; ++i) {
            gain.cells.emplace_back(match.x + (match.horizontal ? i : 0), match.y + (match.horizontal ? 0 : i));
        }
        if (reward.extra_turn && !pending) {
            Log("Turno extra");
            battle_.extra_turn = true;
        }
        // [Letto] 0x001acd38: la scritta compare solo se il jolly trova la casella libera.
        for (int k = 0; k < reward.wildcards; ++k) gain.wildcard |= grid_.PlaceChanceWildcard(match, grid_dice_);
        gains_.push_back(std::move(gain));
        std::vector<ExplodedGain> exploded;
        ResolveExplosion(grid_, match.line.red_skulls, matches, active, other, &exploded);
        // [Letto] ogni gemma esplosa è premiata come un gruppo a sé, con la sua scritta.
        for (const ExplodedGain& one : exploded) gains_.push_back({{{one.x, one.y}}, one.shown});
    }
    if (++consecutive_ == kConsecutiveBonusStep) ApplyConsecutiveBonus(active, other);
}

void BattleLoop::Drain() {
    // [Letta] 0x001a9e78: senza mosse possibili tutti perdono il mana e il tabellone viene rifatto.
    Log("Nessuna mossa possibile: mana azzerato, nuovo tabellone");
    for (Combatant* combatant : combatants_) combatant->mana = {};
    grid_ = {};
    Step(BattleStep::Drained);
    NewBoard();
}

void BattleLoop::Resolve() {
    while (!Over()) {
        const auto matches = grid_.FindMatches(BonusCurve(Skill(Active(), 5)));
        if (!matches.empty()) {
            ResolveMatches(matches);
            Report();
            Step(BattleStep::Cleared);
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
