// Runs the scripts of items and effects with Lua 5.0.2 and connects them to the modifiers.
// It is not the reconstruction of the original code: the names of the Lua functions are the game's.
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

// Battle state that the scripts read and modify besides the two characters of the manager.
struct Battle {
    cGridManager* grid = nullptr;
    cDice* grid_dice = nullptr;    // +0x38c
    cDice* chance_dice = nullptr;  // +0x39c
    std::vector<Combatant*> combatants;  // indexed by Combatant::index
    int current = 0;               // character on turn
    bool extra_turn = false;       // turn +0x2e
    bool game_over = false;        // turn +0x2d
    std::map<int, int> missed_turns;  // turn +0x10 + index*4
    RewardFlags flags;
};

// Data of an effect, from Assets/StatusEffects/*.xml (id, object, duration, stack).
struct EffectDefinition {
    std::string object;  // Lua table
    int duration = 0;
    int max_stack = 0;
};

class ScriptHost {
public:
    // sync_dice is the die of PERCENTILE_CHANCE_SYNC ([Read] 0x001c13c8: integer 1-100).
    explicit ScriptHost(cDice& sync_dice);
    ~ScriptHost();
    ScriptHost(const ScriptHost&) = delete;
    ScriptHost& operator=(const ScriptHost&) = delete;

    // Runs the source, which must define the global table `code`.
    bool Load(const std::string& code, const std::string& source);
    bool LoadFile(const std::string& code, const std::string& path);

    // Loads the game's common scripts (constants and Std_* functions) from assets_dir/Scripts.
    bool LoadStandardScripts(const std::string& assets_dir);

    // The source of `definition.object` must be loaded with Load.
    void DefineEffect(const std::string& code, EffectDefinition definition);
    // Like ADD_STATUS_EFFECT: duration and copies from the definition. false if the code is unknown.
    // negative duration = that of the definition (ADD_STATUS_EFFECT_AND_DURATION states it).
    bool AddEffect(Combatant& combatant, const std::string& code, int duration = -1);

    // Handlers defined by the table `code`. The host must stay alive as long as they are used.
    // [Read] 0x00199948: an item with a 4-character code starting with 'J' (a rune) uses the table `JXXX`; its code
    // stays the "current" one for GET_CURRENT_RUNE_CODE/BASEDATA/POWERDATA.
    std::vector<Hook> Hooks(const std::string& code);
    // Sets (or with an empty table removes) the global script: handlers after the items ([Read] 0x00186348) and gem
    // source ([Read] 0x001a8408, 0x001a8570, 0x001bb468).
    void SetBattleScript(const BattleScript& script);

    // Table from which GET_CURRENT_RUNE_BASEDATA and GET_CURRENT_RUNE_POWERDATA compute the data.
    RuneTable& runes() { return runes_; }
    // Code of the item whose handler is running ("" outside a handler).
    const std::string& current_item() const { return items_.empty() ? empty_ : items_.back(); }

    // Spell table for IS_SPELL_CASTABLE (without a table no spell is castable).
    void SetSpellTable(const SpellTable* table) { spell_table_ = table; }
    // Texts of GET_TEXT; without a library the scripts receive the key.
    void SetTexts(const TextLibrary* texts) { texts_ = texts; }
    // PLAY_SOUND of the scripts: whoever shows the game plays the tag.
    // Effects requested by the scripts: on the cell (x 1..8, y 1..8) or on a fighter (`x` = index, `y` < 0). [Read]
    // ADD_EFFECT_* creates particles (0x001bc140, 0x001bc2a8), ADD_ANIMEFFECT_* an effect of Assets/Effects
    // (0x001bc690, 0x001bc4d0): `animated`.
    void SetEffect(std::function<void(const std::string& name, int x, int y, bool animated)> effect) {
        effect_ = std::move(effect);
    }
    // [Read] ACTIVATE_COMPANION (0x001bbf60): the companion's banner in battle.
    void SetCompanion(std::function<void(const std::string& code)> companion) { companion_ = std::move(companion); }
    void ActivateCompanion(const std::string& code) const {
        if (companion_) companion_(code);
    }
    void ShowEffect(const std::string& name, int x, int y, bool animated) const {
        if (effect_) effect_(name, x, y, animated);
    }
    // Messages of the scripts: fighter (-1 = in the centre) and colour (the MESSAGE_* constants).
    void SetMessage(std::function<void(const std::string& text, int target, int colour)> message) {
        message_ = std::move(message);
    }
    void ShowMessage(const std::string& text, int target, int colour) const {
        if (message_) message_(text, target, colour);
    }
    // Screen points requested by the scripts for the effects (cell x 1..8, y 1..8; fighter) and lightning bolts.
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

    // [Read] 0x001be7e8: EVALUATE_BOARD returns the score of 0x0015e018, not reconstructed: the host provides it.
    void SetBoardEvaluation(int value) { board_evaluation_ = value; }
    // In a real battle the evaluation is redone at every call.
    void SetBoardEvaluator(std::function<int()> evaluator) { board_evaluator_ = std::move(evaluator); }
    int board_evaluation() const { return board_evaluator_ ? board_evaluator_() : board_evaluation_; }
    // IsCastSpellLegal(index of the caster) of the script; without the function the cast is allowed.
    bool IsCastSpellLegal(const std::string& code, Combatant& caster, Combatant& other) {
        return CallBattleFunction(code, "IsCastSpellLegal", caster.index, 0, false, true, &caster, &other) != 0;
    }
    // [Read] 0x001b5b50: ShouldAICastSpell(index of the caster) of the script of spell `code`.
    int ShouldAICastSpell(const std::string& code, Combatant& caster, Combatant& other) {
        return CallBattleFunction(code, "ShouldAICastSpell", caster.index, 0, false, true, &caster, &other);
    }
    const SpellTable* spell_table() const { return spell_table_; }

    // [Read] 0x001b58c8: CastSpell(index of the caster) of the script. `cost` is the cost that HANDLE_SPELL_COST
    // (0x001c0aa8) subtracts. true if the script paid or declared the cast free (NOTIFY_OF_FREE_SPELL).
    bool CastSpell(const std::string& code, Combatant& caster, Combatant& other, const std::array<int, 4>& cost);
    // Chosen target (GET_INPUT_DATA, SET_INPUT_DATA; global vector 0x002f9120).
    void SetInputData(int index, int value) { input_data_[index] = value; }
    int input_data(int index) const {
        const auto found = input_data_.find(index);
        return found == input_data_.end() ? 0 : found->second;
    }
    // Used by HANDLE_SPELL_COST and NOTIFY_OF_FREE_SPELL.
    const std::array<int, 4>& spell_cost() const { return spell_cost_; }
    void MarkSpellPaid() { spell_paid_ = true; }

    // Without a battle the board and turn functions produce an error.
    void SetBattle(Battle* battle) { battle_ = battle; }
    Battle* battle() const { return battle_; }

    // [Read] 0x001c3100: TUTORIAL_ACTIVE returns byte +0x10 of cTutorialManager (0x001ddab8), set to 1 by the
    // constructor (0x001dd8a8). [Unclear] who changes it.
    void SetTutorialActive(bool active) { tutorial_active_ = active; }
    // The menu that IS_MENU_OPEN declares open (empty: none).
    void SetOpenMenu(std::string name) { open_menu_ = std::move(name); }
    const std::string& open_menu() const { return open_menu_; }
    bool tutorial_active() const { return tutorial_active_; }
    // Calls to the tutorial interface functions (TUTORIAL_OPEN, GLOW_WIDGET, OPPTUTE_*): in the original they open
    // windows and hints; here they draw nothing and are recorded as "NAME arg,arg,...".
    const std::vector<std::string>& tutorial_calls() const { return tutorial_calls_; }
    void RecordTutorialCall(std::string call) { tutorial_calls_.push_back(std::move(call)); }
    void ClearTutorialCalls() { tutorial_calls_.clear(); }
    void ClearErrors() { errors_.clear(); }

    // Loading or execution errors, for example game functions not provided yet.
    const std::vector<std::string>& errors() const { return errors_; }

    // For whoever wants to show the activation of an item: side 0 or 1 and slot 0..3 (head, body, weapon, misc).
    void SetItemActivated(std::function<void(int, int)> shown) { item_shown_ = std::move(shown); }
    void ItemActivated();
    // The gems rewarded outside the lines (DESTROY_GEM and the red skulls it makes explode): cell and "+N" per entry.
    void SetGemRewarded(std::function<void(int x, int y, const std::array<int, 7>& shown)> rewarded) {
        gem_rewarded_ = std::move(rewarded);
    }
    void GemRewarded(int x, int y, const std::array<int, 7>& shown) const {
        if (gem_rewarded_) gem_rewarded_(x, y, shown);
    }

    // Used by the functions exposed to Lua.
    Combatant* Find(int index) const;
    cDice& sync_dice() { return sync_dice_; }

private:
    // [Read] 0x001bb058 and similar: calls table.function; without the table it reports an error, without the function
    // it does nothing. With result it returns the function's number ([Read] 0x001bb468: non-numeric = error and 0,
    // absent = -1).
    int CallBattleFunction(const std::string& table, const std::string& function, int first, int second,
                           bool has_second, bool want_result, Combatant* owner, Combatant* other);
    int Call(const std::string& code, HookKind kind, int value, int element, Combatant& owner, Combatant& other);

    lua_State* state_;
    cDice& sync_dice_;
    Battle* battle_ = nullptr;
    std::map<std::string, EffectDefinition> effects_;
    RuneTable runes_;
    std::vector<std::string> items_;  // stack of the items being run ([Read] +0x3c..+0x40 of the item manager)
    std::string empty_;
    std::vector<const Combatant*> owners_;  // who carries each of `items_`
    std::function<void(int, int)> item_shown_;
    std::map<int, Combatant*> combatants_;  // characters visible to the running script
    bool battle_script_ = false;            // the global battle hooks point to this object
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
