#include "cGameMenu.hpp"

#include <algorithm>

#include "cMessageMenu.hpp"
#include "cPauseMenu.hpp"

namespace wargstone {

void cGameMenu::OnOpen() { Refresh(); }

void cGameMenu::SetStarting(bool starting) {
    if (starting) SetText("str_turn", Game().Text("[STARTINGGAME]"));
    else Refresh();
}

void cGameMenu::Refresh() { SetText("str_turn", Format("[TURNN]", battle_.Turn())); }

void cGameMenu::Play(const Action& action) {
    if (!battle_.Play(action)) return;
    mode_ = Mode::Grid;
    Refresh();
    if (battle_.Over() && !done_) {
        done_ = true;
        const auto finished = finished_;
        Close();
        if (finished) finished();
    }
}

// [Letto] 0x001aa1d8: la mossa si sceglie, se è uno scambio si segnano le due celle, e si esegue dopo un secondo.
bool cGameMenu::PrepareEnemy() {
    if (enemy_ || battle_.Over() || battle_.Duel() || battle_.Current() != 1) return false;
    enemy_ = battle_.Suggest();
    if (enemy_->slot >= 0) return false;
    battle_.ShowEnemyMove(*enemy_);
    return true;
}

void cGameMenu::PlayEnemy() {
    if (battle_.Over() || battle_.Duel() || battle_.Current() != 1) return;
    const Action action = enemy_ ? *enemy_ : battle_.Suggest();
    enemy_.reset();
    Play(action);
}

void cGameMenu::PlayHero() {
    if (HeroTurn()) Play(battle_.Suggest());
}

void cGameMenu::Cast(int slot) {
    if (!HeroTurn() || slot < 0 || slot >= battle_.Spells() || !battle_.CanCast(slot)) return;
    slot_ = slot;
    if (battle_.InputOf(slot) == SpellInput::None) {
        Action action;
        action.slot = slot;
        Play(action);
    } else {
        mode_ = Mode::Target;
    }
}

// [Letto] 0x00112970: con una gemma scelta o con una lista aperta, Annulla, L1 e R1 tornano al tabellone (anche il
// tasto della lista opposta); in Gem anche la conferma, e nella scelta del bersaglio ogni tasto diverso da essa.
void cGameMenu::Prompt(Mode before) {
    // [Verificato in gioco] mirando, al posto del turno: «Seleziona bersaglio» ([Letto] cGameMenu::vf03).
    if (mode_ == Mode::Target) SetText("str_turn", Game().Text("[RCLICKCANCELSPELL_GP]"));
    else if (before == Mode::Target) Refresh();
}

void cGameMenu::Button(Pad button) {
    const Mode before = mode_;
    Handle(button);
    if (before != mode_ && !done_) Prompt(before);
}

void cGameMenu::Handle(Pad button) {
    const bool shoulder = button == Pad::HeroSpells || button == Pad::EnemySpells;
    if (shoulder && mode_ != Mode::Grid) {
        mode_ = Mode::Grid;
        return;
    }
    switch (button) {
        case Pad::Pause: Stack().Open(std::make_unique<cPauseMenu>()); break;
        case Pad::Help: help_ = !help_; break;
        case Pad::HeroSpells: mode_ = Mode::Spells; slot_ = 0; break;
        case Pad::EnemySpells: mode_ = Mode::EnemySpells; slot_ = 0; break;
        case Pad::Cancel: mode_ = Mode::Grid; break;
        case Pad::Confirm:
            if (mode_ == Mode::Grid) {
                if (HeroTurn()) mode_ = Mode::Gem;
            } else if (mode_ == Mode::Gem) {
                mode_ = Mode::Grid;
            } else if (mode_ == Mode::Spells) {
                Cast(slot_);
            } else if (mode_ == Mode::Target && HeroTurn()) {
                Action action;
                action.slot = slot_;
                const SpellInput input = battle_.InputOf(slot_);
                action.input0 = input == SpellInput::Row ? y_ : x_;
                action.input1 = input == SpellInput::Grid ? y_ : 0;
                Play(action);
            }
            break;
    }
}

void cGameMenu::Move(int dx, int dy) {
    if (mode_ == Mode::Spells || mode_ == Mode::EnemySpells) {
        slot_ = std::clamp(slot_ + dy, 0, std::max(0, battle_.Spells() - 1));
        return;
    }
    const int x = std::clamp(x_ + dx, 1, 8), y = std::clamp(y_ + dy, 1, 8);
    if (mode_ == Mode::Gem) {
        // [Ipotesi] con la gemma scelta la direzione indica con quale vicina scambiarla.
        if (!HeroTurn() || (x == x_ && y == y_)) return;
        Action action;
        action.x1 = x_;
        action.y1 = y_;
        action.x2 = x;
        action.y2 = y;
        mode_ = Mode::Grid;
        Play(action);
        return;
    }
    x_ = x;
    y_ = y;
}

void cGameMenu::OnCommand(int id) {
    if (id == 100) {
        cMenuStack& stack = Stack();
        stack.Open(std::make_unique<cYesNoMenu>("[ABANDON]", "[ABANDONCONFIRM]", [&stack](bool yes) {
            if (!yes) return;
            stack.Ask({MenuRequest::Kind::AbandonBattle});
            stack.Close("GameMenu");
        }));
    } else if (id >= 40 && id <= 46) {
        const Mode before = mode_;
        Cast(id - 40);  // gli incantesimi dell'eroe toccati col puntatore
        if (before != mode_ && !done_) Prompt(before);
    }
}

}  // namespace wargstone
