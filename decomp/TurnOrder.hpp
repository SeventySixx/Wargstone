// Ordine e passaggio dei turni di battaglia. Ricostruzione di 0x00183e90 (inizio), 0x00184098 (fine turno),
// 0x00184278 (morti) e 0x00184350 (fine partita) sul singleton dei turni (0x00183e18, 0x4c byte).
// Il nome della classe originale non è noto: TurnOrder è un nome di lavoro.
#pragma once

#include <functional>
#include <string>
#include <vector>

#include "BoardRewards.hpp"

namespace wargstone {

// Record del giocatore (0xa8 byte, array a *0x002f5a68) con i campi letti dai turni.
struct Participant {
    Combatant* combatant = nullptr;  // +0
    int team = 0;                    // +0xc
    bool flag10 = false;             // +0x10: eroe ([Verificato] sul bonus della quinta risoluzione)
    bool flag11 = false;             // +0x11 [Da chiarire]
    bool alive = true;               // +0x12
};

struct TurnOrder {
    // Campi del singleton (offset originali).
    std::vector<int> order;       // +0x00: indice di giocatore per posizione
    std::vector<int> missed;      // +0x10: turni da saltare per giocatore
    int position = 0;             // +0x24: posizione corrente in order
    int round = 0;                // +0x28: aumenta quando la posizione torna a 0
    bool victory = false;         // +0x2c [Ipotesi]: il primo vivo è l'eroe alla fine della partita
    bool game_over = false;       // +0x2d
    bool extra_turn = false;      // +0x2e

    // Modalità in cui 0x00183e90 usa un solo giocatore e 0x00184278 non segna i morti (valori 2, 5, 6 di
    // +0x1c del record di modalità): significato [Da chiarire].
    bool single_player_mode = false;
    // DAT_002ff9ba diverso da 0: 0x00184350 non dichiara mai la fine della partita.
    bool game_over_disabled = false;

    int Current() const { return order[position]; }
    // [Letta] 0x00183e90: sceglie chi inizia (abilità 5 più alta, poi esperienza, poi oro, prima il primo
    // in caso di parità) e ordina gli altri in sequenza circolare.
    void Begin(std::vector<Participant>& players);
    // [Letta] 0x00184278: segna morto chi ha vita sotto 1. Restituisce vero se qualcuno è morto adesso.
    bool MarkDead(std::vector<Participant>& players) const;
    // [Letta] 0x00184350: la partita finisce quando tutti i vivi hanno la stessa squadra (anche nessuno).
    bool CheckGameOver(const std::vector<Participant>& players);
    // [Letta] 0x00184098: chiude il turno. start_turn(giocatore, round) rappresenta 0x00164318 (scadenza degli
    // effetti e OnStartTurn del nuovo giocatore). Il turno extra non lo richiama.
    void EndTurn(std::vector<Participant>& players, const std::function<void(int, int)>& start_turn);

private:
    void Advance();
};

// Stato della macchina a stati della griglia (+0x348 di cGridManager), smistata da 0x001a9cc0. I valori sono quelli
// originali; i nomi sono di lavoro e dedotti dai punti di scrittura ([Ipotesi]).
enum class BoardState : int {
    Resolve = 1,         // 0x001aa6f8: cerca le linee, premi, caduta; a fine catena passa il turno
    SwapAnimation = 2,   // 0x001aa438: scambio in corso (anche quello illecito) e caduta delle gemme
    PlayerInput = 3,     // attesa della mossa di chi gioca con il controllo (flag +0x11 del record attivo)
    PlayerInputIdle = 4, // come 3, con +0x11 spento
    AiMove = 5,          // 0x001aa1d8: sceglie la mossa del mostro
    Refill = 6,          // nessuna mossa disponibile (0x001ab608): 0x001a9e78 rimescola
    End = 8,             // fine della partita nella modalità 4 (contatore di mosse esaurito)
};

struct ResolutionEnd {
    BoardState state = BoardState::Resolve;
    bool turn_ended = false;  // 0x00184098 è stato chiamato
};

// [Letta] Coda di 0x001aa6f8 quando la risoluzione non trova altre linee (vale anche per uno scambio illecito, che
// passa da SwapAnimation a Resolve senza linee). `mode` è +0x1c del record di modalità.
//  - nessuna mossa disponibile (0x001ab608): modalità 2 verifica la fine partita, le altre vanno a Refill; il turno
//    non passa;
//  - altrimenti 0x00184098 passa il turno e lo stato dipende dal nuovo giocatore: con il controllo (flag +0x10 del
//    record, o DAT_002f7518) va a PlayerInput se il flag +0x11 è acceso, a PlayerInputIdle altrimenti; senza controllo
//    va a AiMove, ma resta su Resolve se +0x388 è spento. [Letto] +0x388 è spento dai setup delle modalità 2, 5 e 6
//    (0x00169040, 0x00169920, 0x0016a060, 0x0016a640), acceso dal reset (0x001a8840) e da TUTORIAL_GAME_PLAY.
// La modalità 4 ha una coda propria: vedi TutorialMoves.
ResolutionEnd FinishResolution(TurnOrder& turns, std::vector<Participant>& players,
                               const std::function<void(int, int)>& start_turn, int mode, bool has_legal_move,
                               bool free_play = true, bool everyone_controlled = false);

// Modalità 4 della griglia (+0x1c del record di setup, 0x00165ab8): coda di 0x001aa6f8 con contatore di mosse.
// [Letta] Stato nei campi della griglia: +0x354 mosse rimaste, +0x358 nome della funzione da chiamare alla fine,
// +0x35c mossa illecita appena fatta. TUTORIAL_GAME_RUN(mosse, nome) li imposta e va allo stato 3
// (0x001c36e8); TUTORIAL_GAME_PLAY (0x001c38a0) rimette contatore 9999, modalità 1, stato 1 e accende gli indicatori.
// [Verificato per assenza] Nessuno script del disco chiama TUTORIAL_GAME_RUN/OPEN/ADD_* e nessun codice scrive 4
// nel campo `+0x1c` del record di setup: la modalità 4 sembra non raggiungibile nel gioco originale.
struct TutorialMoves {
    int moves_left = 9999;       // +0x354
    std::string callback;        // +0x358
    bool illegal_move = false;   // +0x35c
};

// [Letta] 0x001a8f9c: in modalità 4 uno scambio illecito accende +0x35c prima della penalità.
inline void MarkIllegalSwap(TutorialMoves& moves) { moves.illegal_move = true; }

// [Letta] 0x001ab314..0x001ab380 (risoluzione senza altre linee, modalità 4): dopo una mossa illecita il flag
// si spegne e si torna allo stato 3 senza consumare la mossa; altrimenti scende il contatore e, sotto 1, lo stato
// diventa End e si chiama `callback` (0x0032e024, con il nome o la stringa vuota). Con mosse rimaste lo stato non
// cambia (Resolve). [Da chiarire] Resta in Resolve: il corpo di 0x001aa6f8 sarebbe ripetuto a ogni ciclo.
BoardState FinishTutorialResolution(TutorialMoves& moves, const std::function<void(const std::string&)>& callback);

}  // namespace wargstone
