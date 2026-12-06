#include "TurnOrder.hpp"

namespace wargstone {

void TurnOrder::Begin(std::vector<Participant>& players) {
    const int count = static_cast<int>(players.size());
    int start = 0, best_skill = -1, best_xp = -1, best_gold = -1;
    for (int i = 0; i < count; ++i) {
        Combatant& c = *players[i].combatant;
        const int skill = Skill(c, 5);
        // Strettamente maggiore: a parità completa resta il primo (0x00183e90).
        if (skill > best_skill || (skill == best_skill && (c.xp > best_xp || (c.xp == best_xp && c.gold > best_gold)))) {
            best_skill = skill;
            best_xp = c.xp;
            best_gold = c.gold;
            start = i;
        }
    }
    int n = count;
    if (single_player_mode) {
        start = 0;
        n = 1;
    }
    order.assign(n, 0);
    missed.assign(n, 0);
    for (int i = 0; i < n; ++i) order[i] = (start + i) % n;
    victory = game_over = extra_turn = false;
    position = 0;
    round = 1;
}

void TurnOrder::Advance() {
    position = (position + 1) % static_cast<int>(order.size());
    if (position == 0) ++round;
}

bool TurnOrder::MarkDead(std::vector<Participant>& players) const {
    if (single_player_mode) return false;
    bool any = false;
    for (Participant& p : players) {
        if (p.alive && p.combatant->life < 1) {
            p.alive = false;
            any = true;
        }
    }
    return any;
}

bool TurnOrder::CheckGameOver(const std::vector<Participant>& players) {
    if (game_over_disabled) return false;
    int hero = -1, team = -1;
    bool victory_flag = false;
    const int count = static_cast<int>(players.size());
    for (int i = 0; i < count; ++i) {
        const Participant& p = players[i];
        if (p.flag11 && p.flag10 && hero < 0) hero = i;
        if (!p.alive) continue;
        if (team < 0) {
            team = p.team;
            victory_flag = i == hero;
        } else if (team != p.team) {
            return false;
        }
    }
    victory = victory_flag;
    game_over = true;
    return true;
}

void TurnOrder::EndTurn(std::vector<Participant>& players, const std::function<void(int, int)>& start_turn) {
    if (round == 0) {  // primo richiamo dopo il reset (0x00184070): non passa il turno
        round = 1;
        return;
    }
    if (MarkDead(players) && CheckGameOver(players)) return;
    if (extra_turn) {
        extra_turn = false;
        return;
    }
    Advance();
    while (missed[Current()] > 0) {
        --missed[Current()];
        Advance();
    }
    start_turn(Current(), round);
    if (MarkDead(players) && CheckGameOver(players)) return;
    if (missed[Current()] > 0) {
        --missed[Current()];
        EndTurn(players, start_turn);
    }
}

ResolutionEnd FinishResolution(TurnOrder& turns, std::vector<Participant>& players,
                               const std::function<void(int, int)>& start_turn, int mode, bool has_legal_move,
                               bool free_play, bool everyone_controlled) {
    ResolutionEnd end;
    if (!has_legal_move) {
        if (mode == 2) {
            turns.CheckGameOver(players);
        } else {
            end.state = BoardState::Refill;
        }
        return end;
    }
    turns.EndTurn(players, start_turn);
    end.turn_ended = true;
    // [Letta] 0x001aa6f8 richiama 0x001ab608 dopo il passaggio: la griglia è la stessa, quindi lo stesso esito.
    const Participant& next = players[turns.Current()];
    if (next.flag10 || everyone_controlled) {  // 0x00184658
        end.state = next.flag11 ? BoardState::PlayerInput : BoardState::PlayerInputIdle;  // 0x001846b0
    } else {
        end.state = free_play ? BoardState::AiMove : BoardState::Resolve;
    }
    return end;
}

BoardState FinishTutorialResolution(TutorialMoves& moves, const std::function<void(const std::string&)>& callback) {
    if (moves.illegal_move) {
        moves.illegal_move = false;
        return BoardState::PlayerInput;
    }
    if (--moves.moves_left > 0) return BoardState::Resolve;
    if (callback) callback(moves.callback);
    return BoardState::End;
}

}  // namespace wargstone
