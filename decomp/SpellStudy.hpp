// Lo studio di un incantesimo da un prigioniero (Torre del Mago): battaglia di modalità 6, senza avversario.
#pragma once

#include <array>
#include <vector>

#include "BoardRewards.hpp"
#include "Spells.hpp"
#include "cDice.hpp"
#include "cGridManager.hpp"

namespace wargstone {

// Obiettivi nell'ordine terra, fuoco, aria, acqua, pergamene.
using StudyTargets = std::array<int, 5>;

// [Letta] 0x00152a00: pergamene = (score - 100) / 50; base = score / 7 + 4 x costo massimo + somma dei costi, data
// all'elemento che costa di più, poi 3/4, 1/2 e 1/4 agli altri in ordine di costo. Ogni obiettivo vale almeno 3.
StudyTargets StudyTargetsFor(const Spell& spell);

// [Letta] 0x0016a060 (preparazione), 0x001ac2d8 / 0x001acd38 (linee) e 0x00154a98 (conteggio): arrivano gemme normali,
// non ci sono turni extra né penalità; una linea da 4 lascia una pergamena e vale il doppio, una da 5 ne lascia due e
// vale il triplo; un obiettivo raggiunto toglie dal tabellone le gemme di quel tipo.
class SpellStudy {
public:
    SpellStudy(Combatant& hero, const StudyTargets& targets, unsigned seed);

    // Scambia due celle adiacenti (x 0..7, y 1..8) e risolve. false, senza cambiare nulla, se non forma una linea.
    bool Play(int x1, int y1, int x2, int y2);
    bool Learned() const { return progress_ == targets_; }
    // Riuscito, oppure senza più mosse (fallito).
    bool Over() const { return Learned() || !grid_.HasLegalMove(); }
    const cGridManager& grid() const { return grid_; }
    void Watch(BoardObserver watch) { watch_ = std::move(watch); }
    // Gli annunci del passo appena comunicato a chi guarda.
    const std::vector<BoardNote>& notes() const { return notes_; }
    const StudyTargets& targets() const { return targets_; }
    const StudyTargets& progress() const { return progress_; }

private:
    void ResolveLine(const Match& match, const std::vector<Match>& matches);
    void Explode(const std::vector<std::pair<int, int>>& red_skulls, const std::vector<Match>& matches);
    void Count(int target, int amount);
    void ClearUseless();
    void Resolve();

    Combatant& hero_;
    StudyTargets targets_{}, progress_{};
    cDice grid_dice_, chance_dice_;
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
