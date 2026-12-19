// The screens of the three games without opponent: cCaptureMenu, cSpellGameMenu and cItemGameMenu (original names,
// RTTI).
#pragma once

#include <functional>
#include <string>

#include "../CapturePuzzle.hpp"
#include "../ForgePuzzle.hpp"
#include "../SpellStudy.hpp"
#include "cSageMenu.hpp"

namespace wargstone {

// Common part: cursor on the grid, chosen gem, swap and abandonment.
class cPuzzleMenu : public cSageMenu {
public:
    void Retext(const TextLibrary&) override { Refresh(); }  // port
    struct Puzzle {
        std::function<bool(int x1, int y1, int x2, int y2)> play;  // x 0..7, y 1..8
        std::function<bool()> over, won;
    };
    void OnOpen() override;
    void OnCommand(int id) override;  // 100: abandon
    void Confirm();                   // chooses or releases the gem under the cursor
    void Move(int dx, int dy);
    // Port (mouse): the cursor under the pointer; with a gem chosen it stays on it.
    void Point(int x, int y);
    // Whoever draws the animations: while `busy` there is no swap and the trial does not close; `refused` shows the
    // swap that forms no lines.
    void Animate(std::function<bool()> busy, std::function<void(int x1, int y1, int x2, int y2)> refused);
    // When animations are over: updates the points and, if the trial is finished, closes the screen.
    void Tick();
    // If present, when the trial is over it is called instead of closing: then `Finish` is needed.
    void OnOver(std::function<void(bool won)> announce) { over_ = std::move(announce); }
    void Finish(bool won);  // closes the screen
    void Abandon();  // exit from the pause: the trial is lost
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
    int x_ = 4, y_ = 4;  // [Verified in game] in the study the cursor starts from the fifth column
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
    int hero_;  // whose name to write; -1 none
};

class cItemGameMenu : public cPuzzleMenu {
public:
    void Retext(const TextLibrary& before) override;  // port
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
