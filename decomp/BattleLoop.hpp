// Una battaglia intera con il codice ricostruito: griglia, turni, premi, incantesimi, effetti e mostro.
// Non è la ricostruzione di una funzione originale: riproduce l'ordine degli stati di cGridManager (+0x348) senza
// animazioni. Le scelte non lette nel gioco sono segnate [Ipotesi].
#pragma once

#include <cstdint>
#include <functional>
#include <string>
#include <vector>

#include "GameData.hpp"
#include "MonsterAI.hpp"
#include "ScriptHost.hpp"
#include "Spells.hpp"
#include "TurnOrder.hpp"

namespace wargstone {

// Mossa di chi ha il turno. Coordinate come negli script: x e y da 1 a 8, y = 1 in alto.
struct Action {
    int slot = -1;  // incantesimo da lanciare; -1 = scambio
    int x1 = 0, y1 = 0, x2 = 0, y2 = 0;
    // Bersaglio dell'incantesimo: GET_INPUT_DATA(0) e (1). [Letta] dagli script del mostro: griglia (x, y),
    // riga (y), colonna (x).
    int input0 = 0, input1 = 0;
};

// I passi intermedi di una mossa, per chi la vuole mostrare: serve al nostro programma, non è del gioco.
enum class BattleStep {
    Swapped,  // gemme scambiate, prima della caduta
    Cast,     // incantesimo eseguito, prima della caduta
    Cleared,  // linee tolte e premi dati
    Fallen,   // gemme cadute e nuove entrate (anche il tabellone iniziale o rifatto)
    Settled,  // mossa finita: turno passato
    Drained,  // nessuna mossa possibile: mana azzerato e tabellone vuoto, prima di rifarlo
    Refused   // scambio che non forma linee: le gemme tornano al loro posto
};

// I premi di una linea, per chi li vuole mostrare: le sue celle (x, y) e i «+N».
struct LineGain {
    std::vector<std::pair<int, int>> cells;
    std::array<int, 7> shown{};
    bool wildcard = false;  // il tiro fortunato ha lasciato un jolly: scritta «Jolly!»
};

class BattleLoop {
public:
    // I combattenti devono avere indice 0 (eroe) e 1 (mostro) ed essere già preparati (BattleSetup).
    // `difficulty` è il campo +0x44 dell'intelligenza del mostro (1 nella partita osservata).
    BattleLoop(ScriptHost& scripts, const SpellTable& spells, Combatant& hero, Combatant& monster, std::uint32_t seed,
               int difficulty = 1);
    ~BattleLoop();
    BattleLoop(const BattleLoop&) = delete;
    BattleLoop& operator=(const BattleLoop&) = delete;

    // Riempie il tabellone, esegue OnStartBattle e sceglie chi inizia. Porting: `first` (0 o 1) lo impone.
    void Start(int first = -1);
    bool Over() const { return turns_.game_over; }
    int Current() const { return turns_.Current(); }
    int Turn() const { return turns_.round; }
    const cGridManager& grid() const { return grid_; }
    // Validi a battaglia finita: il premio, e quanto l'eroe ha raccolto sul tabellone durante la battaglia.
    const Reward& reward() const { return reward_; }
    int battle_gold() const { return battle_gold_; }
    int battle_xp() const { return battle_xp_; }
    cGridManager& grid() { return grid_; }
    // Le linee dell'ultimo passo Cleared.
    const std::vector<LineGain>& gains() const { return gains_; }
    int resisted_element() const { return resisted_element_; }  // dell'ultimo incantesimo contrastato, 1..4

    // Il giocatore di turno può lanciare lo slot adesso?
    bool CanCast(int slot);
    // La scelta del gioco per chi ha il turno: un incantesimo oppure lo scambio migliore.
    Action Suggest();
    // Porting: lo scambio da suggerire a chi ha il turno, col criterio del mostro a difficoltà massima e i pesi dei
    // suoi incantesimi. Non tocca i dadi della partita; `score` resta -10000 se non c'è alcuna mossa.
    BestMove Hint();
    // Esegue la mossa e tutto ciò che segue fino al turno successivo. false se la mossa non è ammessa.
    bool Play(const Action& action);
    // [Letta] 0x001110a0: allo scadere del tempo il turno passa senza mosse.
    void Pass();

    // Per il confronto con il gioco (tests/replay_battle.cpp): riparte a metà battaglia da uno stato dato, con i
    // combattenti già impostati; i dadi si possono sovrascrivere.
    void Resume(const cGridManager& grid, const TurnOrder& turns, const std::vector<Participant>& players,
                const RewardFlags& flags);
    const TurnOrder& turns() const { return turns_; }
    cDice& grid_dice() { return grid_dice_; }
    cDice& chance_dice() { return chance_dice_; }
    cDice& resist_dice() { return resist_dice_; }

    // Chiamata a ogni passo, con il tabellone e i combattenti già aggiornati.
    void SetWatcher(std::function<void(BattleStep)> watcher) { watcher_ = std::move(watcher); }

    // Messaggi di quello che succede.
    void SetLog(std::function<void(const std::string&)> log) { log_ = std::move(log); }

private:
    Combatant& Active() { return *combatants_[turns_.Current()]; }
    Combatant& Other() { return *combatants_[1 - turns_.Current()]; }
    void Resolve();
    void ResolveMatches(const std::vector<Match>& matches);
    void Fall();
    void Refill();
    void NewBoard();
    void Drain();
    bool CheckOver();
    void Finish();
    void ToScripts();
    void FromScripts();
    void Report();
    void Log(const std::string& text) {
        if (log_) log_(text);
    }

    ScriptHost& scripts_;
    const SpellTable& spells_;
    Combatant* combatants_[2];
    cGridManager grid_;
    IncomingGems queue_{};  // +0x248
    cDice grid_dice_, chance_dice_, resist_dice_, ai_dice_, reward_dice_;
    Reward reward_;
    int battle_gold_ = 0, battle_xp_ = 0;  // valori iniziali finché la battaglia è in corso (record +0x1c, +0x20)
    bool finished_ = false;
    int difficulty_;
    AiWeights weights_{};
    TurnOrder turns_;
    std::vector<Participant> players_;
    Battle battle_;
    int consecutive_ = 0;  // +0x3ac
    std::vector<LineGain> gains_;
    int resisted_element_ = 0;
    int shown_life_[2] = {0, 0};
    std::function<void(const std::string&)> log_;
    void Step(BattleStep step) {
        if (watcher_) watcher_(step);
    }
    std::function<void(BattleStep)> watcher_;
};

}  // namespace wargstone
