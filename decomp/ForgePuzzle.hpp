// La forgia: creazione di un oggetto runico (battaglia di modalità 5, senza avversario).
#pragma once

#include <utility>
#include <vector>

#include "cDice.hpp"
#include "cGridManager.hpp"

namespace wargstone {

// [Letta] 0x001476a0: difficoltà = (somma dei diff_add delle tre rune) x (prodotto dei diff_mult).
// [Letta] 0x0012c790: martelli da distruggere = (difficoltà - 100) / 55, fra 1 e 21.
int ForgeTarget(int difficulty);
// [Letta] 0x001476a0: indice del testo FORGEITEMS_TARGET0..9 mostrato nella scelta delle rune.
int ForgeDifficultyLabel(int difficulty);

// [Letta] 0x0016a640 (preparazione), 0x001ac2d8 (linee lunghe), 0x0012e830 (punti). Tre martelli sul tabellone
// iniziale, altri fra le gemme in arrivo; nessun jolly, turno extra o penalità. Distruggere martelli dà un punto
// ciascuno e, se l'obiettivo non è raggiunto, svuota tutto il tabellone. Una linea da 4 distrugge la riga o la
// colonna; una da 5 anche tutte le gemme del suo tipo.
class ForgePuzzle {
public:
    ForgePuzzle(int target, unsigned seed);

    // Scambia due celle adiacenti (x 0..7, y 1..8) e risolve. false, senza cambiare nulla, se non forma una linea.
    bool Play(int x1, int y1, int x2, int y2);
    bool Forged() const { return score_ >= target_; }
    // Riuscito, oppure senza più mosse (fallito).
    bool Over() const { return Forged() || !grid_.HasLegalMove(); }
    const cGridManager& grid() const { return grid_; }
    void Watch(BoardObserver watch) { watch_ = std::move(watch); }
    // Gli annunci del passo appena comunicato a chi guarda.
    const std::vector<BoardNote>& notes() const { return notes_; }
    int score() const { return score_; }
    int target() const { return target_; }

private:
    void Resolve();
    void ResolveLine(const Match& match, const std::vector<Match>& matches);
    void Destroy(int x, int y);
    void Explode(const std::vector<std::pair<int, int>>& red_skulls, const std::vector<Match>& matches);
    void Score(int hammers);

    int target_, score_ = 0;
    cDice dice_;
    cGridManager grid_;
    BoardObserver watch_;
    std::vector<BoardNote> notes_;
    void Step(BoardStep step) {
        if (watch_) watch_(step);
        notes_.clear();
    }
    IncomingGems queue_{};
};

}  // namespace wargstone
