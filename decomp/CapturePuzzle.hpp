// La cattura dei mostri: un tabellone fisso da svuotare del tutto (battaglia di modalità 2).
#pragma once

#include <vector>

#include "GameData.hpp"
#include "cGridManager.hpp"

namespace wargstone {

// [Letta] 0x00169040: il tabellone è quello del file del mostro (righe 1-8), la coda delle gemme in arrivo è vuota e
// sono spenti gli indicatori +0x384..+0x38b: niente gemme nuove, jolly, turni extra, linee lunghe, mosse del mostro né
// penalità per gli scambi che non formano linee.
class CapturePuzzle {
public:
    explicit CapturePuzzle(const MonsterData& monster);

    // Scambia due celle adiacenti (x 0..7, y 1..8) e risolve. false, senza cambiare nulla, se non forma una linea.
    bool Play(int x1, int y1, int x2, int y2);
    // [Letta] 0x001ab608: la prova finisce quando non restano mosse; [Letta] 0x001a9a38: riesce se il tabellone è vuoto.
    bool Over() const { return !grid_.HasLegalMove(); }
    bool Captured() const;
    const cGridManager& grid() const { return grid_; }
    void Watch(BoardObserver watch) { watch_ = std::move(watch); }
    // Gli annunci del passo appena comunicato a chi guarda.
    const std::vector<BoardNote>& notes() const { return notes_; }

private:
    cGridManager grid_;
    BoardObserver watch_;
    std::vector<BoardNote> notes_;
    void Step(BoardStep step) {
        if (watch_) watch_(step);
        notes_.clear();
    }
};

}  // namespace wargstone
