#include "cPuzzleMenus.hpp"

#include <algorithm>

#include "cMessageMenu.hpp"

namespace wargstone {

void cPuzzleMenu::OnOpen() { Refresh(); }

void cPuzzleMenu::Finish(bool won) {
    if (done_) return;
    done_ = true;
    const auto finished = finished_;
    Close();
    if (finished) finished(won);
}

void cPuzzleMenu::Confirm() { selected_ = !selected_; }

void cPuzzleMenu::Move(int dx, int dy) {
    const int x = std::clamp(x_ + dx, 0, 7), y = std::clamp(y_ + dy, 1, 8);
    if (!selected_) {
        x_ = x;
        y_ = y;
        return;
    }
    if (x == x_ && y == y_) return;
    selected_ = false;
    if (!puzzle_.play(x_, y_, x, y)) return;
    Refresh();
    if (puzzle_.over()) Finish(puzzle_.won());
}

void cPuzzleMenu::OnCommand(int id) {
    if (id != 100) return;
    cMenuStack& stack = Stack();
    const std::string name = Name();
    stack.Open(std::make_unique<cYesNoMenu>("[ABANDON]", "[ABANDONCONFIRM]", [this, &stack, name](bool yes) {
        // La schermata può essere già stata chiusa nel frattempo.
        if (yes && stack.Find(name) == this) Finish(false);
    }));
}

cCaptureMenu::cCaptureMenu(int hero, std::string monster, CapturePuzzle& puzzle, std::function<void(bool)> finished)
    : cPuzzleMenu("CaptureMenu",
                  {[&puzzle](int a, int b, int c, int d) { return puzzle.Play(a, b, c, d); },
                   [&puzzle] { return puzzle.Over(); }, [&puzzle] { return puzzle.Captured(); }},
                  std::move(finished)),
      hero_(hero), monster_(std::move(monster)) {}

void cCaptureMenu::Refresh() {
    SetText("str_name0", Utf8(Game().heroes.at(static_cast<std::size_t>(hero_)).name));
    SetText("str_name1", Game().Text("[MONSTER_" + monster_ + "_NAME]"));
}

cSpellGameMenu::cSpellGameMenu(std::string spell, SpellStudy& study, std::function<void(bool)> finished)
    : cPuzzleMenu("SpellGameMenu",
                  {[&study](int a, int b, int c, int d) { return study.Play(a, b, c, d); },
                   [&study] { return study.Over(); }, [&study] { return study.Learned(); }},
                  std::move(finished)),
      spell_(std::move(spell)) {}

void cSpellGameMenu::Refresh() {
    SetText("str_name1", Game().Text("[SPELL_" + spell_ + "_NAME]"));
    SetText("str_desc1", Game().Text("[SPELL_" + spell_ + "_DESC]"));
}

cItemGameMenu::cItemGameMenu(std::u16string item_name, ForgePuzzle& forge, std::function<void(bool)> finished)
    : cPuzzleMenu("ItemGameMenu",
                  {[&forge](int a, int b, int c, int d) { return forge.Play(a, b, c, d); },
                   [&forge] { return forge.Over(); }, [&forge] { return forge.Forged(); }},
                  std::move(finished)),
      item_name_(std::move(item_name)), forge_(forge) {}

void cItemGameMenu::Refresh() {
    SetText("str_name1", Utf8(item_name_));
    // [Ipotesi] un'incudine per punto da fare, accesa quando è fatto.
    for (int i = 0; i < 21; ++i) {
        const std::string name = "icon_point" + std::to_string(i);
        Show(name, i < forge_.target());
        if (Widget* icon = Layout().Find(name)) icon->graphic = i < forge_.score() ? "img_hammanv_on" : "img_hammanv_off";
    }
}

}  // namespace wargstone
