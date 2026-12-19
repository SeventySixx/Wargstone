// The battle screen (cGameMenu, RTTI): cursor on the grid, spell lists, targets.
#pragma once

#include <functional>
#include <optional>

#include "../BattleLoop.hpp"
#include "../Spells.hpp"
#include "cSageMenu.hpp"

namespace wargstone {

// What the screen asks of the battle; LoopControl ties it to the BattleLoop.
class BattleControl {
public:
    virtual ~BattleControl() = default;
    virtual bool Over() const = 0;
    virtual int Current() const = 0;  // 0 the hero, 1 the monster
    virtual int Turn() const = 0;
    // Two-player duel: side 1 is moved by a player too.
    virtual bool Duel() const { return false; }
    virtual int Spells() const = 0;   // hero's spells
    virtual bool CanCast(int slot) = 0;
    virtual SpellInput InputOf(int slot) const = 0;
    virtual Action Suggest() = 0;
    virtual bool Play(const Action& action) = 0;
    // What the focus can go to in the panel of the mover (`enemy` false) or of the opponent.
    virtual int SpellCount(bool enemy) const { return enemy ? 0 : Spells(); }
    virtual bool HasItem(bool /*enemy*/, int /*slot*/) const { return false; }  // slots 0..3, two by two
    virtual int EffectCount(bool /*enemy*/) const { return 0; }
    // The move the monster is about to make, to mark it on the board.
    virtual void ShowEnemyMove(const Action&) {}
};

class LoopControl : public BattleControl {
public:
    LoopControl(BattleLoop& loop, const SpellTable& table, const Combatant& hero)
        : loop_(loop), table_(table), hero_(hero) {}
    bool Over() const override { return loop_.Over(); }
    int Current() const override { return loop_.Current(); }
    int Turn() const override { return loop_.Turn(); }
    int Spells() const override { return static_cast<int>(hero_.spells.size()); }
    bool CanCast(int slot) override { return loop_.CanCast(slot); }
    SpellInput InputOf(int slot) const override {
        const Spell* spell = table_.Find(hero_.spells.at(static_cast<std::size_t>(slot)));
        return spell ? spell->input : SpellInput::None;
    }
    Action Suggest() override { return loop_.Suggest(); }
    bool Play(const Action& action) override { return loop_.Play(action); }

private:
    BattleLoop& loop_;
    const SpellTable& table_;
    const Combatant& hero_;
};

class cGameMenu : public cSageMenu {
public:
    void Retext(const TextLibrary&) override { Refresh(); }  // port
    // States of +0x10c: grid, gem chosen, spells of the hero or of the enemy; plus the target choice. Info: the focus
    // is on another entry of the panel (states 4..12 of +0x10c), told by `part()`.
    enum class Mode { Grid, Gem, Spells, EnemySpells, Target, Info };
    enum class Part { Resistances, Items, Effects, Skills };
    // Pad buttons as vf23 receives them (0x00112970).
    enum class Pad { Confirm = 0, Cancel = 1, Help = 3, HeroSpells = 4, EnemySpells = 5, Pause = 7 };

    cGameMenu(BattleControl& battle, std::function<void()> finished)
        : cSageMenu("GameMenu"), battle_(battle), finished_(std::move(finished)) {}
    void OnOpen() override;           // 0x00110510
    void OnCommand(int id) override;  // 0x00110f48
    void OnFocusBack() override { Refresh(); }

    void Button(Pad button);
    // Below the board, before the first turn, "Starting game..." ([Read] cGameMenu::vf03).
    void SetStarting(bool starting);
    // D-pad: moves the cursor, swaps the chosen gem or scrolls the list. y grows downwards.
    void Move(int dx, int dy);
    // Port (mouse): the pointer over a cell of the board or over an entry of a panel (`enemy` as in the lists); away
    // from the panels the focus goes back to the board. While aiming only the board follows the pointer.
    void Point(int x, int y);
    void PointSpell(bool enemy, int slot);
    void PointPart(bool enemy, Part part, int index);
    void PointAway();
    // The monster's turn, called by the program when the animations are over: first the choice, shown on the board
    // (true if it is a swap), then the execution.
    bool PrepareEnemy();
    void PlayEnemy();
    // The suggested move for the hero too (automatic tests of the program).
    void PlayHero();

    Mode mode() const { return mode_; }
    int x() const { return x_; }
    int y() const { return y_; }
    int slot() const { return slot_; }
    bool help() const { return help_ || pointed_; }  // port: pointing with the mouse opens the box
    // With Mode::Info: the entry, the panel (true = the opponent); `slot()` is its index.
    Part part() const { return part_; }
    bool info_enemy() const { return info_enemy_; }

private:
    bool HeroTurn() const { return !battle_.Over() && (battle_.Current() == 0 || battle_.Duel()); }
    void Cast(int slot);
    void Handle(Pad button);
    void Prompt(Mode before);  // the text below the board after a state change
    void Play(const Action& action);
    void Refresh();
    // [Read] 0x00112220, 0x0011b188..0x0011b3b8: the focus among the entries of a panel.
    void FocusSpell(int index);
    void Focus(Part part, int index);
    void FocusAboveItems();
    void FocusItemsFromBelow();
    void FocusBelowEffects();
    void MoveInfo(int dx, int dy);

    BattleControl& battle_;
    std::function<void()> finished_;
    Mode mode_ = Mode::Grid;
    int x_ = 5, y_ = 4, slot_ = 0;  // [Verified in game] starts from the fifth column
    std::optional<Action> enemy_;  // the monster's move already chosen
    bool help_ = false, done_ = false;
    bool pointed_ = false;  // port: the focus on a panel comes from the mouse
    Part part_ = Part::Resistances;
    bool info_enemy_ = false;
    std::pair<int, int> button_sound_turn_{-1, -1};  // (round, player) of the last L1/R1 `snd_buttdown`
};

}  // namespace wargstone
