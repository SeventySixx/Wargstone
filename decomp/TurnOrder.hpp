// Order and passing of the battle turns. Reconstruction of 0x00183e90 (start), 0x00184098 (end of turn), 0x00184278
// (deaths) and 0x00184350 (end of game) on the turn singleton (0x00183e18, 0x4c bytes). The original class name is not
// known: TurnOrder is a working name.
#pragma once

#include <functional>
#include <string>
#include <vector>

#include "BoardRewards.hpp"

namespace wargstone {

// Player record (0xa8 bytes, array at *0x002f5a68) with the fields read by the turns.
struct Participant {
    Combatant* combatant = nullptr;  // +0
    int team = 0;                    // +0xc
    bool flag10 = false;             // +0x10: hero ([Verified] on the bonus of the fifth resolution)
    bool flag11 = false;             // +0x11 [Unclear]
    bool alive = true;               // +0x12
};

struct TurnOrder {
    // Singleton fields (original offsets).
    std::vector<int> order;       // +0x00: player index by position
    std::vector<int> missed;      // +0x10: turns to skip per player
    int position = 0;             // +0x24: current position in order
    int round = 0;                // +0x28: increases when the position returns to 0
    bool victory = false;         // +0x2c [Hypothesis]: the first alive is the hero at the end of the game
    bool game_over = false;       // +0x2d
    bool extra_turn = false;      // +0x2e

    // Mode in which 0x00183e90 uses a single player and 0x00184278 does not mark the dead (values 2, 5, 6 of +0x1c of
    // the mode record): meaning [Unclear].
    bool single_player_mode = false;
    // DAT_002ff9ba different from 0: 0x00184350 never declares the game over.
    bool game_over_disabled = false;

    int Current() const { return order[position]; }
    // [Read] 0x00183e90: chooses who starts (highest skill 5, then experience, then gold, the first before on a tie)
    // and orders the others in circular sequence.
    void Begin(std::vector<Participant>& players);
    // [Read] 0x00184278: marks dead whoever has life below 1. Returns true if someone died just now.
    bool MarkDead(std::vector<Participant>& players) const;
    // [Read] 0x00184350: the game ends when all the living have the same team (also nobody).
    bool CheckGameOver(const std::vector<Participant>& players);
    // [Read] 0x00184098: closes the turn. start_turn(player, round) stands for 0x00164318 (expiry of the effects and
    // OnStartTurn of the new player). The extra turn does not call it.
    void EndTurn(std::vector<Participant>& players, const std::function<void(int, int)>& start_turn);

private:
    void Advance();
};

// State of the grid state machine (+0x348 of cGridManager), dispatched by 0x001a9cc0. The values are the original ones;
// the names are working names deduced from the places where they are written ([Hypothesis]).
enum class BoardState : int {
    Resolve = 1,         // 0x001aa6f8: looks for lines, rewards, fall; at the end of the chain passes the turn
    SwapAnimation = 2,   // 0x001aa438: swap in progress (also the illegal one) and fall of the gems
    PlayerInput = 3,     // waiting for the move of the player with control (flag +0x11 of the active record)
    PlayerInputIdle = 4, // like 3, with +0x11 off
    AiMove = 5,          // 0x001aa1d8: chooses the monster's move
    Refill = 6,          // no move available (0x001ab608): 0x001a9e78 reshuffles
    End = 8,             // end of the game in mode 4 (move counter exhausted)
};

struct ResolutionEnd {
    BoardState state = BoardState::Resolve;
    bool turn_ended = false;  // 0x00184098 was called
};

// [Read] Tail of 0x001aa6f8 when the resolution finds no more lines (also applies to an illegal swap, which goes from
// SwapAnimation to Resolve without lines). `mode` is +0x1c of the mode record.
//  - no move available (0x001ab608): mode 2 checks the end of the game, the others go to Refill; the turn
//    does not pass;
//  - otherwise 0x00184098 passes the turn and the state depends on the new player: with control (flag +0x10 of the
//    record, or DAT_002f7518) it goes to PlayerInput if flag +0x11 is on, to PlayerInputIdle otherwise; without control
//    it goes to AiMove, but stays on Resolve if +0x388 is off. [Read] +0x388 is turned off by the setups of modes 2, 5
//    and 6
//    (0x00169040, 0x00169920, 0x0016a060, 0x0016a640), turned on by the reset (0x001a8840) and by TUTORIAL_GAME_PLAY.
//    Mode 4 has its own tail: see TutorialMoves.
ResolutionEnd FinishResolution(TurnOrder& turns, std::vector<Participant>& players,
                               const std::function<void(int, int)>& start_turn, int mode, bool has_legal_move,
                               bool free_play = true, bool everyone_controlled = false);

// Mode 4 of the grid (+0x1c of the setup record, 0x00165ab8): tail of 0x001aa6f8 with a move counter. [Read] State in
// the grid fields: +0x354 moves left, +0x358 name of the function to call at the end, +0x35c illegal move just made.
// TUTORIAL_GAME_RUN(moves, name) sets them and goes to state 3 (0x001c36e8); TUTORIAL_GAME_PLAY (0x001c38a0) puts
// counter 9999, mode 1, state 1 back and turns the flags on. [Verified by absence] No script on the disc calls
// TUTORIAL_GAME_RUN/OPEN/ADD_* and no code writes 4 into field `+0x1c` of the setup record: mode 4 seems unreachable in
// the original game.
struct TutorialMoves {
    int moves_left = 9999;       // +0x354
    std::string callback;        // +0x358
    bool illegal_move = false;   // +0x35c
};

// [Read] 0x001a8f9c: in mode 4 an illegal swap turns on +0x35c before the penalty.
inline void MarkIllegalSwap(TutorialMoves& moves) { moves.illegal_move = true; }

// [Read] 0x001ab314..0x001ab380 (resolution without more lines, mode 4): after an illegal move the flag turns off and
// it goes back to state 3 without consuming the move; otherwise the counter goes down and, below 1, the state becomes
// End and `callback` is called (0x0032e024, with the name or the empty string). With moves left the state does not
// change (Resolve). [Unclear] It stays in Resolve: the body of 0x001aa6f8 would be repeated at every cycle.
BoardState FinishTutorialResolution(TutorialMoves& moves, const std::function<void(const std::string&)>& callback);

}  // namespace wargstone
