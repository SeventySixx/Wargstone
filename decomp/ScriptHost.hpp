// Esegue gli script di oggetti ed effetti con Lua 5.0.2 e li collega ai modificatori.
// Non è la ricostruzione del codice originale: i nomi delle funzioni Lua sono quelli del gioco.
#pragma once

#include <array>
#include <functional>
#include <map>
#include <string>
#include <vector>

#include "BattleScript.hpp"
#include "BoardRewards.hpp"
#include "RuneTable.hpp"
#include "Spells.hpp"
#include "TextLibrary.hpp"

struct lua_State;

namespace wargstone {

// Stato di battaglia che gli script leggono e modificano oltre ai due personaggi del gestore.
struct Battle {
    cGridManager* grid = nullptr;
    cDice* grid_dice = nullptr;    // +0x38c
    cDice* chance_dice = nullptr;  // +0x39c
    std::vector<Combatant*> combatants;  // indicizzati per Combatant::index
    int current = 0;               // personaggio di turno
    bool extra_turn = false;       // turno +0x2e
    bool game_over = false;        // turno +0x2d
    std::map<int, int> missed_turns;  // turno +0x10 + indice*4
    RewardFlags flags;
};

// Dati di un effetto, da Assets/StatusEffects/*.xml (id, object, duration, stack).
struct EffectDefinition {
    std::string object;  // tabella Lua
    int duration = 0;
    int max_stack = 0;
};

class ScriptHost {
public:
    // sync_dice è il dado di PERCENTILE_CHANCE_SYNC ([Letta] 0x001c13c8: intero 1-100).
    explicit ScriptHost(cDice& sync_dice);
    ~ScriptHost();
    ScriptHost(const ScriptHost&) = delete;
    ScriptHost& operator=(const ScriptHost&) = delete;

    // Esegue il sorgente, che deve definire la tabella globale `code`.
    bool Load(const std::string& code, const std::string& source);
    bool LoadFile(const std::string& code, const std::string& path);

    // Carica gli script comuni del gioco (costanti e funzioni Std_*) da assets_dir/Scripts.
    bool LoadStandardScripts(const std::string& assets_dir);

    // Il sorgente di `definition.object` va caricato con Load.
    void DefineEffect(const std::string& code, EffectDefinition definition);
    // Come ADD_STATUS_EFFECT: durata e copie dalla definizione. false se il codice è ignoto.
    // duration negativa = quella della definizione (ADD_STATUS_EFFECT_AND_DURATION la indica).
    bool AddEffect(Combatant& combatant, const std::string& code, int duration = -1);

    // Gestori definiti dalla tabella `code`. L'host deve restare in vita finché sono usati.
    // [Letta] 0x00199948: un oggetto con codice di 4 caratteri che inizia per 'J' (una runa) usa la tabella
    // `JXXX`; il suo codice resta quello "corrente" per GET_CURRENT_RUNE_CODE/BASEDATA/POWERDATA.
    std::vector<Hook> Hooks(const std::string& code);
    // Imposta (o con tabella vuota toglie) lo script globale: gestori dopo gli oggetti ([Letta] 0x00186348) e
    // sorgente delle gemme ([Letta] 0x001a8408, 0x001a8570, 0x001bb468).
    void SetBattleScript(const BattleScript& script);

    // Tabella da cui GET_CURRENT_RUNE_BASEDATA e GET_CURRENT_RUNE_POWERDATA calcolano i dati.
    RuneTable& runes() { return runes_; }
    // Codice dell'oggetto di cui si sta eseguendo un gestore ("" fuori da un gestore).
    const std::string& current_item() const { return items_.empty() ? empty_ : items_.back(); }

    // Tabella degli incantesimi per IS_SPELL_CASTABLE (senza tabella nessun incantesimo è lanciabile).
    void SetSpellTable(const SpellTable* table) { spell_table_ = table; }
    // Testi di GET_TEXT; senza libreria gli script ricevono la chiave.
    void SetTexts(const TextLibrary* texts) { texts_ = texts; }
    // PLAY_SOUND degli script: chi mostra la partita suona il tag.
    // Effetti chiesti dagli script: sulla casella (x 1..8, y 1..8) o su un combattente (`x` = indice, `y` < 0).
    // [Letta] ADD_EFFECT_* crea particelle (0x001bc140, 0x001bc2a8), ADD_ANIMEFFECT_* un effetto di Assets/Effects
    // (0x001bc690, 0x001bc4d0): `animated`.
    void SetEffect(std::function<void(const std::string& name, int x, int y, bool animated)> effect) {
        effect_ = std::move(effect);
    }
    // [Letta] ACTIVATE_COMPANION (0x001bbf60): il banner del compagno in battaglia.
    void SetCompanion(std::function<void(const std::string& code)> companion) { companion_ = std::move(companion); }
    void ActivateCompanion(const std::string& code) const {
        if (companion_) companion_(code);
    }
    void ShowEffect(const std::string& name, int x, int y, bool animated) const {
        if (effect_) effect_(name, x, y, animated);
    }
    // Messaggi degli script: combattente (-1 = al centro) e colore (le costanti MESSAGE_*).
    void SetMessage(std::function<void(const std::string& text, int target, int colour)> message) {
        message_ = std::move(message);
    }
    void ShowMessage(const std::string& text, int target, int colour) const {
        if (message_) message_(text, target, colour);
    }
    // Punti dello schermo chiesti dagli script per gli effetti (casella x 1..8, y 1..8; combattente) e saette.
    using Point = std::pair<int, int>;
    void SetScreenPoints(std::function<Point(int x, int y)> grid, std::function<Point(int index)> character) {
        grid_point_ = std::move(grid);
        character_point_ = std::move(character);
    }
    Point GridPoint(int x, int y) const { return grid_point_ ? grid_point_(x, y) : Point{}; }
    Point CharacterPoint(int index) const { return character_point_ ? character_point_(index) : Point{}; }
    void SetLightning(std::function<void(Point from, Point to, float seconds)> lightning) {
        lightning_ = std::move(lightning);
    }
    void ShowLightning(Point from, Point to, float seconds) const {
        if (lightning_) lightning_(from, to, seconds);
    }
    void SetSound(std::function<void(const std::string&)> sound) { sound_ = std::move(sound); }
    void PlaySound(const std::string& tag) const {
        if (sound_) sound_(tag);
    }
    const TextLibrary* texts() const { return texts_; }

    // [Letta] 0x001be7e8: EVALUATE_BOARD restituisce il voto di 0x0015e018, non ricostruito: lo fornisce l'host.
    void SetBoardEvaluation(int value) { board_evaluation_ = value; }
    // In una battaglia vera la valutazione si rifà a ogni chiamata.
    void SetBoardEvaluator(std::function<int()> evaluator) { board_evaluator_ = std::move(evaluator); }
    int board_evaluation() const { return board_evaluator_ ? board_evaluator_() : board_evaluation_; }
    // IsCastSpellLegal(indice di chi lancia) dello script; senza la funzione il lancio è ammesso.
    bool IsCastSpellLegal(const std::string& code, Combatant& caster, Combatant& other) {
        return CallBattleFunction(code, "IsCastSpellLegal", caster.index, 0, false, true, &caster, &other) != 0;
    }
    // [Letta] 0x001b5b50: ShouldAICastSpell(indice di chi lancia) dello script dell'incantesimo `code`.
    int ShouldAICastSpell(const std::string& code, Combatant& caster, Combatant& other) {
        return CallBattleFunction(code, "ShouldAICastSpell", caster.index, 0, false, true, &caster, &other);
    }
    const SpellTable* spell_table() const { return spell_table_; }

    // [Letta] 0x001b58c8: CastSpell(indice di chi lancia) dello script. `cost` è il costo che HANDLE_SPELL_COST
    // (0x001c0aa8) sottrae. true se lo script ha pagato o dichiarato gratuito il lancio (NOTIFY_OF_FREE_SPELL).
    bool CastSpell(const std::string& code, Combatant& caster, Combatant& other, const std::array<int, 4>& cost);
    // Bersaglio scelto (GET_INPUT_DATA, SET_INPUT_DATA; vettore globale 0x002f9120).
    void SetInputData(int index, int value) { input_data_[index] = value; }
    int input_data(int index) const {
        const auto found = input_data_.find(index);
        return found == input_data_.end() ? 0 : found->second;
    }
    // Usati da HANDLE_SPELL_COST e NOTIFY_OF_FREE_SPELL.
    const std::array<int, 4>& spell_cost() const { return spell_cost_; }
    void MarkSpellPaid() { spell_paid_ = true; }

    // Senza battaglia le funzioni di tabellone e turno producono un errore.
    void SetBattle(Battle* battle) { battle_ = battle; }
    Battle* battle() const { return battle_; }

    // [Letta] 0x001c3100: TUTORIAL_ACTIVE restituisce il byte +0x10 del cTutorialManager (0x001ddab8), messo a 1
    // dal costruttore (0x001dd8a8). [Da chiarire] chi lo cambia.
    void SetTutorialActive(bool active) { tutorial_active_ = active; }
    // Il menu che IS_MENU_OPEN dichiara aperto (vuoto: nessuno).
    void SetOpenMenu(std::string name) { open_menu_ = std::move(name); }
    const std::string& open_menu() const { return open_menu_; }
    bool tutorial_active() const { return tutorial_active_; }
    // Chiamate alle funzioni di interfaccia del tutorial (TUTORIAL_OPEN, GLOW_WIDGET, OPPTUTE_*): nell'originale
    // aprono finestre e suggerimenti; qui non disegnano nulla e si registrano come "NOME arg,arg,...".
    const std::vector<std::string>& tutorial_calls() const { return tutorial_calls_; }
    void RecordTutorialCall(std::string call) { tutorial_calls_.push_back(std::move(call)); }
    void ClearTutorialCalls() { tutorial_calls_.clear(); }
    void ClearErrors() { errors_.clear(); }

    // Errori di caricamento o di esecuzione, per esempio funzioni del gioco non ancora fornite.
    const std::vector<std::string>& errors() const { return errors_; }

    // Chi vuole mostrare l'attivazione di un oggetto: lato 0 o 1 e posto 0..3 (testa, corpo, arma, vario).
    void SetItemActivated(std::function<void(int, int)> shown) { item_shown_ = std::move(shown); }
    void ItemActivated();
    // Le gemme premiate fuori dalle linee (DESTROY_GEM e i teschi rossi che fa esplodere): cella e «+N» per voce.
    void SetGemRewarded(std::function<void(int x, int y, const std::array<int, 7>& shown)> rewarded) {
        gem_rewarded_ = std::move(rewarded);
    }
    void GemRewarded(int x, int y, const std::array<int, 7>& shown) const {
        if (gem_rewarded_) gem_rewarded_(x, y, shown);
    }

    // Usati dalle funzioni esposte a Lua.
    Combatant* Find(int index) const;
    cDice& sync_dice() { return sync_dice_; }

private:
    // [Letta] 0x001bb058 e simili: chiama table.function; senza tabella segnala un errore, senza funzione non fa nulla.
    // Con result restituisce il numero della funzione ([Letta] 0x001bb468: non numerico = errore e 0, assente = -1).
    int CallBattleFunction(const std::string& table, const std::string& function, int first, int second,
                           bool has_second, bool want_result, Combatant* owner, Combatant* other);
    int Call(const std::string& code, HookKind kind, int value, int element, Combatant& owner, Combatant& other);

    lua_State* state_;
    cDice& sync_dice_;
    Battle* battle_ = nullptr;
    std::map<std::string, EffectDefinition> effects_;
    RuneTable runes_;
    std::vector<std::string> items_;  // pila degli oggetti in esecuzione ([Letta] +0x3c..+0x40 del gestore oggetti)
    std::string empty_;
    std::vector<const Combatant*> owners_;  // chi porta ciascuno di `items_`
    std::function<void(int, int)> item_shown_;
    std::map<int, Combatant*> combatants_;  // personaggi visibili allo script in esecuzione
    bool battle_script_ = false;            // gli hook globali di battaglia puntano a questo oggetto
    std::vector<std::string> errors_;
    const SpellTable* spell_table_ = nullptr;
    const TextLibrary* texts_ = nullptr;
    std::function<void(const std::string&)> sound_;
    std::function<void(const std::string&, int, int, bool)> effect_;
    std::function<void(const std::string&)> companion_;
    std::function<void(const std::string&, int, int)> message_;
    std::function<void(int, int, const std::array<int, 7>&)> gem_rewarded_;
    std::function<Point(int, int)> grid_point_;
    std::function<Point(int)> character_point_;
    std::function<void(Point, Point, float)> lightning_;
    std::map<int, int> input_data_;
    std::array<int, 4> spell_cost_{};
    bool spell_paid_ = false;
    bool tutorial_active_ = true;
    std::string open_menu_;
    int board_evaluation_ = 0;
    std::function<int()> board_evaluator_;
    std::vector<std::string> tutorial_calls_;
};

}  // namespace wargstone
