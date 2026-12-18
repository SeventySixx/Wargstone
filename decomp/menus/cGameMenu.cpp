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
    if (!HeroTurn()) return;
    Action action = battle_.Suggest();
    // Il suggerimento è quello dei mostri, che non hanno incantesimi con un bersaglio libero: se manca, il centro.
    if (action.slot >= 0 && battle_.InputOf(action.slot) != SpellInput::None && action.input0 < 1) {
        action.input0 = action.input1 = 4;
    }
    Play(action);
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
        case Pad::HeroSpells:
        case Pad::EnemySpells:
            info_enemy_ = button == Pad::EnemySpells;
            // [Verificato in PCSX2, 2026-12-16] la prima volta in ogni turno, L1 e R1 (stesso widget `butt_mini`, 0x00224f68)
            // fanno suonare `snd_buttdown`; poi tacciono fino al turno dopo. [Ipotesi] la regola esatta del ripristino.
            if (const std::pair<int, int> turn{battle_.Turn(), battle_.Current()}; turn != button_sound_turn_) {
                button_sound_turn_ = turn;
                Stack().Sound("snd_buttdown");
            }
            // [Letto] 0x00112970: senza incantesimi il fuoco va sugli oggetti.
            if (battle_.SpellCount(info_enemy_) > 0) FocusSpell(0);
            else FocusItemsFromBelow();
            break;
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

void cGameMenu::FocusSpell(int index) {
    mode_ = info_enemy_ ? Mode::EnemySpells : Mode::Spells;
    slot_ = index;
}

void cGameMenu::Focus(Part part, int index) {
    mode_ = Mode::Info;
    part_ = part;
    slot_ = index;
}

void cGameMenu::FocusAboveItems() { Focus(battle_.EffectCount(info_enemy_) > 0 ? Part::Effects : Part::Skills, 0); }

// Le caselle vuote si saltano (scelta dell'utente: nell'originale prendono il fuoco senza riquadro).
void cGameMenu::FocusItemsFromBelow() {
    for (int slot = 3; slot >= 0; --slot) {
        if (battle_.HasItem(info_enemy_, slot)) return Focus(Part::Items, slot);
    }
    FocusAboveItems();
}

void cGameMenu::FocusBelowEffects() {
    for (int slot = 0; slot < 4; ++slot) {
        if (battle_.HasItem(info_enemy_, slot)) return Focus(Part::Items, slot);
    }
    Focus(Part::Resistances, 1);
}

void cGameMenu::MoveInfo(int dx, int dy) {
    switch (part_) {
        case Part::Resistances:
            if (dx != 0) slot_ = (slot_ + dx + 4) % 4;
            else if (dy < 0) FocusItemsFromBelow();
            else if (dy > 0 && battle_.SpellCount(info_enemy_) > 0) FocusSpell(0);
            break;
        case Part::Items: {
            if (dx != 0) {
                if (battle_.HasItem(info_enemy_, slot_ ^ 1)) slot_ ^= 1;
                break;
            }
            if (dy == 0) break;
            const int column = slot_ % 2, row = slot_ / 2 + dy;
            if (row >= 0 && row < 2) {
                for (const int slot : {row * 2 + column, row * 2 + 1 - column}) {
                    if (battle_.HasItem(info_enemy_, slot)) return Focus(Part::Items, slot);
                }
            }
            if (dy < 0) FocusAboveItems();
            else Focus(Part::Resistances, column == 0 ? 1 : 2);
            break;
        }
        case Part::Effects: {
            const int count = battle_.EffectCount(info_enemy_);
            if (count <= 0) Focus(Part::Skills, 0);
            else if (dx != 0) slot_ = (slot_ + dx + count) % count;
            else if (dy < 0) Focus(Part::Skills, 0);
            else if (dy > 0) FocusBelowEffects();
            break;
        }
        case Part::Skills:
            if ((dy > 0 || dx < 0) && battle_.EffectCount(info_enemy_) > 0) Focus(Part::Effects, 0);
            else if (dy > 0) FocusBelowEffects();
            break;
    }
}

void cGameMenu::Move(int dx, int dy) {
    if (mode_ == Mode::Spells || mode_ == Mode::EnemySpells) {
        if (dy < 0 && slot_ == 0) Focus(Part::Resistances, 1);
        else slot_ = std::clamp(slot_ + dy, 0, std::max(0, battle_.SpellCount(info_enemy_) - 1));
        return;
    }
    if (mode_ == Mode::Info) return MoveInfo(dx, dy);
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
