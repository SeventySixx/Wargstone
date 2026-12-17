// Le schermate dei tre giochi senza avversario: cCaptureMenu, cSpellGameMenu e cItemGameMenu (nomi originali, RTTI).
#pragma once

#include <functional>
#include <string>

#include "../CapturePuzzle.hpp"
#include "../ForgePuzzle.hpp"
#include "../SpellStudy.hpp"
#include "cSageMenu.hpp"

namespace wargstone {

// Parte comune: cursore sulla griglia, gemma scelta, scambio e abbandono.
class cPuzzleMenu : public cSageMenu {
public:
    void Retext(const TextLibrary&) override { Refresh(); }  // porting
    struct Puzzle {
        std::function<bool(int x1, int y1, int x2, int y2)> play;  // x 0..7, y 1..8
        std::function<bool()> over, won;
    };
    void OnOpen() override;
    void OnCommand(int id) override;  // 100: abbandona
    void Confirm();                   // sceglie o lascia la gemma sotto il cursore
    void Move(int dx, int dy);
    // Chi disegna le animazioni: finché `busy` non si scambia e la prova non si chiude; `refused` mostra lo scambio
    // che non forma linee.
    void Animate(std::function<bool()> busy, std::function<void(int x1, int y1, int x2, int y2)> refused);
    // Ad animazioni finite: aggiorna i punti e, se la prova è conclusa, chiude la schermata.
    void Tick();
    // Se c'è, a prova finita viene chiamata al posto della chiusura: poi serve `Finish`.
    void OnOver(std::function<void(bool won)> announce) { over_ = std::move(announce); }
    void Finish(bool won);  // chiude la schermata
    void Abandon();  // uscita dalla pausa: la prova è persa
    void OnAbandon(std::function<void()> told) { abandon_ = std::move(told); }

    int x() const { return x_; }
    int y() const { return y_; }
    bool selected() const { return selected_; }

protected:
    cPuzzleMenu(std::string name, Puzzle puzzle, std::function<void(bool won)> finished)
        : cSageMenu(std::move(name)), puzzle_(std::move(puzzle)), finished_(std::move(finished)) {}
    virtual void Refresh() {}

private:

    bool Busy() const { return busy_ && busy_(); }

    Puzzle puzzle_;
    std::function<bool()> busy_;
    std::function<void()> abandon_;
    std::function<void(bool)> over_;
    bool announced_ = false;
    std::function<void(int, int, int, int)> refused_;
    std::function<void(bool)> finished_;
    int x_ = 4, y_ = 4;  // [Verificato in gioco] nello studio il cursore parte dalla quinta colonna
    bool selected_ = false, done_ = false;
};

class cCaptureMenu : public cPuzzleMenu {
public:
    cCaptureMenu(int hero, std::string monster, CapturePuzzle& puzzle, std::function<void(bool)> finished);

private:
    void Refresh() override;
    int hero_;
    std::string monster_;
};

class cSpellGameMenu : public cPuzzleMenu {
public:
    cSpellGameMenu(std::string spell, SpellStudy& study, std::function<void(bool)> finished, int hero = -1);

private:
    void Refresh() override;
    std::string spell_;
    int hero_;  // di cui scrivere il nome; -1 nessuno
};

class cItemGameMenu : public cPuzzleMenu {
public:
    void Retext(const TextLibrary& before) override;  // porting
    cItemGameMenu(std::u16string item_name, ForgePuzzle& forge, std::function<void(bool)> finished,
                  std::string description = {}, int hero = -1);

private:
    void Refresh() override;
    std::u16string item_name_;
    ForgePuzzle& forge_;
    std::string description_;
    int hero_;
};

}  // namespace wargstone
