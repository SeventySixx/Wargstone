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

// [Read] 0x001aa1d8: the move is chosen, if it is a swap the two cells are marked, and it is carried out after one
// second.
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
    // The hint is the monsters' one, which have no spells with a free target: if missing, the centre.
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

// [Read] 0x00112970: with a gem chosen or a list open, Cancel, L1 and R1 go back to the board (also the button of the
// opposite list); in Gem also confirm, and in target choice every button other than it.
void cGameMenu::Prompt(Mode before) {
    // [Verified in game] while aiming, in place of the turn: "Select target" ([Read] cGameMenu::vf03).
    if (mode_ == Mode::Target) SetText("str_turn", Game().Text("[RCLICKCANCELSPELL_GP]"));
    else if (before == Mode::Target) Refresh();
}

void cGameMenu::Point(int x, int y) {
    PointAway();
    if (mode_ == Mode::Gem) return;  // the ring stays on the chosen gem
    if (mode_ != Mode::Target) mode_ = Mode::Grid;
    x_ = std::clamp(x, 1, 8);
    y_ = std::clamp(y, 1, 8);
}

void cGameMenu::PointSpell(bool enemy, int slot) {
    if (mode_ == Mode::Gem || mode_ == Mode::Target) return;
    info_enemy_ = enemy;
    FocusSpell(slot);
    pointed_ = true;
}

void cGameMenu::PointPart(bool enemy, Part part, int index) {
    if (mode_ == Mode::Gem || mode_ == Mode::Target) return;
    info_enemy_ = enemy;
    Focus(part, index);
    pointed_ = true;
}

void cGameMenu::PointAway() {
    if (pointed_ && (mode_ == Mode::Spells || mode_ == Mode::EnemySpells || mode_ == Mode::Info)) mode_ = Mode::Grid;
    pointed_ = false;
}

void cGameMenu::Button(Pad button) {
    pointed_ = false;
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
            // [Verified in PCSX2, 2026-12-16] the first time in each turn, L1 and R1 (same widget `butt_mini`,
            // 0x00224f68) play `snd_buttdown`; then they are silent until the next turn. [Hypothesis] the exact rule of
            // the reset.
            if (const std::pair<int, int> turn{battle_.Turn(), battle_.Current()}; turn != button_sound_turn_) {
                button_sound_turn_ = turn;
                Stack().Sound("snd_buttdown");
            }
            // [Read] 0x00112970: without spells the focus goes to the items.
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

// Empty cells are skipped (user's choice: in the original they take focus without a frame).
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
    pointed_ = false;
    if (mode_ == Mode::Spells || mode_ == Mode::EnemySpells) {
        if (dy < 0 && slot_ == 0) Focus(Part::Resistances, 1);
        else slot_ = std::clamp(slot_ + dy, 0, std::max(0, battle_.SpellCount(info_enemy_) - 1));
        return;
    }
    if (mode_ == Mode::Info) return MoveInfo(dx, dy);
    const int x = std::clamp(x_ + dx, 1, 8), y = std::clamp(y_ + dy, 1, 8);
    if (mode_ == Mode::Gem) {
        // [Hypothesis] with the gem chosen the direction tells which neighbour to swap it with.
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
        Cast(id - 40);  // the hero's spells touched with the pointer
        if (before != mode_ && !done_) Prompt(before);
    }
}

}  // namespace wargstone
