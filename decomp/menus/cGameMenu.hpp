// La schermata di battaglia (cGameMenu, RTTI): cursore sulla griglia, liste degli incantesimi, bersagli.
#pragma once

#include <functional>
#include <optional>

#include "../BattleLoop.hpp"
#include "../Spells.hpp"
#include "cSageMenu.hpp"

namespace wargstone {

// Quello che la schermata chiede alla battaglia; LoopControl lo lega al BattleLoop.
class BattleControl {
public:
    virtual ~BattleControl() = default;
    virtual bool Over() const = 0;
    virtual int Current() const = 0;  // 0 l'eroe, 1 il mostro
    virtual int Turn() const = 0;
    // Sfida a due: anche il lato 1 è mosso da un giocatore.
    virtual bool Duel() const { return false; }
    virtual int Spells() const = 0;   // incantesimi dell'eroe
    virtual bool CanCast(int slot) = 0;
    virtual SpellInput InputOf(int slot) const = 0;
    virtual Action Suggest() = 0;
    virtual bool Play(const Action& action) = 0;
    // La mossa che il mostro sta per fare, per segnarla sul tabellone.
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
    // Stati di +0x10c: griglia, gemma scelta, incantesimi dell'eroe o del nemico; in più la scelta del bersaglio.
    enum class Mode { Grid, Gem, Spells, EnemySpells, Target };
    // Tasti del pad come li riceve vf23 (0x00112970).
    enum class Pad { Confirm = 0, Cancel = 1, Help = 3, HeroSpells = 4, EnemySpells = 5, Pause = 7 };

    cGameMenu(BattleControl& battle, std::function<void()> finished)
        : cSageMenu("GameMenu"), battle_(battle), finished_(std::move(finished)) {}
    void OnOpen() override;           // 0x00110510
    void OnCommand(int id) override;  // 0x00110f48
    void OnFocusBack() override { Refresh(); }

    void Button(Pad button);
    // Sotto il tabellone, prima del primo turno, «Avvio della partita...» ([Letto] cGameMenu::vf03).
    void SetStarting(bool starting);
    // Croce direzionale: muove il cursore, scambia la gemma scelta o scorre la lista. y cresce verso il basso.
    void Move(int dx, int dy);
    // Il turno del mostro, chiamato dal programma quando le animazioni sono finite: prima la scelta, mostrata sul
    // tabellone (vero se è uno scambio), poi l'esecuzione.
    bool PrepareEnemy();
    void PlayEnemy();
    // La mossa suggerita anche per l'eroe (prove automatiche del programma).
    void PlayHero();

    Mode mode() const { return mode_; }
    int x() const { return x_; }
    int y() const { return y_; }
    int slot() const { return slot_; }
    bool help() const { return help_; }

private:
    bool HeroTurn() const { return !battle_.Over() && (battle_.Current() == 0 || battle_.Duel()); }
    void Cast(int slot);
    void Handle(Pad button);
    void Prompt(Mode before);  // il testo sotto il tabellone dopo un cambio di stato
    void Play(const Action& action);
    void Refresh();

    BattleControl& battle_;
    std::function<void()> finished_;
    Mode mode_ = Mode::Grid;
    int x_ = 5, y_ = 4, slot_ = 0;  // [Verificato in gioco] si parte dalla quinta colonna
    std::optional<Action> enemy_;  // la mossa del mostro già scelta
    bool help_ = false, done_ = false;
};

}  // namespace wargstone
