// Ordine e passaggio dei turni di battaglia. Ricostruzione di 0x00183e90 (inizio), 0x00184098 (fine turno),
// 0x00184278 (morti) e 0x00184350 (fine partita) sul singleton dei turni (0x00183e18, 0x4c byte).
// Il nome della classe originale non è noto: TurnOrder è un nome di lavoro.
#pragma once

#include <functional>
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

}  // namespace wargstone
