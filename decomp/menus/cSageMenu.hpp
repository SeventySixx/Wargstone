// The screens: cSageMenu (original name, RTTI), base of all the `c...Menu`, and the stack that opens and closes them.
// Methods and fields are ours. Here is the logic (what they show and what they do); drawing is done by `cMenu`.
// Evidence: docs/public/TECHNICAL_NOTES.md
#pragma once

#include <functional>
#include <map>
#include <memory>
#include <string>
#include <vector>

#include "../CityMenu.hpp"
#include "../GameData.hpp"
#include "../HeroSave.hpp"
#include "../QuestWorld.hpp"
#include "../Quests.hpp"
#include "../RuneKeeper.hpp"
#include "../RuneTable.hpp"
#include "../Shop.hpp"
#include "../Spells.hpp"
#include "../TextLibrary.hpp"
#include "../cHiScoreTable.hpp"
#include "../cMenu.hpp"
#include "../cDice.hpp"
#include "../cOptionsManager.hpp"

namespace wargstone {

// Things a screen asks of the rest of the program (battle, map, exit...).
struct MenuRequest {
    // OpenScreen: a screen not yet reconstructed, with the name of its file.
    enum class Kind { Quit, OpenRecompSettings, InstantBattle, StartQuest, SaveHeroes, SaveSettings, OpenScreen, RescanHeroes, LeaveGame, QuestAccepted, QuestAbandoned,
                      ChosenBattle, CaptureBattle,
                      StudySpell, TrainMount, ForgeItem,
                      Travel, Siege, QuestStep, SeekRune, AbandonBattle, StartDuel };
    Kind kind;
    int hero = -1;
    std::string screen{};  // screen, quest or monster
    bool scale = false;   // opponent at the hero's level
    int opponent = -1;    // StartDuel: the second player's hero
    std::string quest{};  // QuestStep: the quest of the chosen entry
};

// What a quest's script can tell about itself.
struct QuestStatus {
    std::string progress;  // OnQueryProgress
    int percentage = 0;    // OnQueryPercentage
    int difficulty = 0;    // 0..4
};

// The action that a quest in progress has in a place.
struct PlaceQuest {
    std::string quest, label;
};

// State common to all the screens.
struct MenuGame {
    const TextLibrary* texts = nullptr;
    const cTextMetrics* metrics = nullptr;  // the character widths, for the texts that choose the box
    std::vector<SaveHero> heroes;
    std::map<std::string, ProfessionData> professions;  // by code
    const WorldMap* map = nullptr;
    const std::vector<Rumor>* rumors = nullptr;
    const std::vector<QuestData>* quests = nullptr;
    const ItemTable* items = nullptr;
    const std::vector<CompanionData>* companions = nullptr;
    const std::vector<MonsterData>* monsters = nullptr;  // in the order of the game's table
    const SpellTable* spells = nullptr;
    const RuneTable* runes = nullptr;
    const cHiScoreTable* records[2] = {nullptr, nullptr};  // single player, multiplayer
    // [Planned] the name generator (0x001a4428, `.nam` files) is not reconstructed.
    std::function<std::u16string(bool female)> random_name;
    cDice dice{1};
    int hero_tab = 0;  // [Verified in game] the inventory reopens on the last tab seen
    const std::vector<RuneSite>* rune_sites = nullptr;
    // Asked of the scripts: the state of a quest in progress and the action it has in a place (one entry per quest).
    std::function<QuestStatus(int hero, const std::string& quest)> quest_status;
    std::function<std::vector<PlaceQuest>(int hero, const std::string& place)> quest_actions;
    std::vector<bool> damaged;  // cHero+0x1f1: damaged file; empty = none
    cOptionsManager options;
    bool tutorials = true;  // cTutorialMgr +0x10
    std::u16string last_hero;       // "Last Hero" setting
    int time_limit = 0;             // "Time Limit", 0..4
    int duel_time_limit = 0;        // port: that of the two-player duel, 0..7 (5..7 = 20, 25, 30 seconds)
    int difficulty = 1;             // "Difficulty", 0..2
    bool instant_text = false;      // port: in the dialogues every page appears whole
    // The award of each code (Awards/*.lua scripts, QUEST_ADD_SKILL): skills 0..6 and points.
    std::map<std::string, std::pair<int, int>> awards;

    std::string Text(const std::string& key) const { return texts ? texts->Get(key) : key; }
};

class cMenuStack;

std::string Utf8(const std::u16string& text);

class cSageMenu {
public:
    explicit cSageMenu(std::string name) : name_(std::move(name)) {}
    virtual ~cSageMenu() = default;

    const std::string& Name() const { return name_; }  // file name in Screens/
    cMenu& Layout() { return layout_; }
    void HideTwinButtons();  // removes the TextButtons that repeat a pad button
    const std::string& Focus() const { return focus_; }
    void SetFocus(const std::string& widget) { focus_ = widget; }

    virtual void OnOpen() {}                       // vf19
    virtual void OnCommand(int /*id*/) {}          // vf11: button pressed
    virtual void OnSelect(int /*id*/, int /*index*/) {}  // vf18: entry of a drop-down
    virtual void OnFocusBack() {}                  // back to the top of the stack
    // Port: the language changed; the composed texts are rewritten (`before`: the previous ones). See Retext.cpp.
    virtual void Retext(const TextLibrary& /*before*/) {}
    virtual void OnFocusMoved() {}                 // the pad chose another button
    virtual bool HasLayout() const { return true; }  // false: the screen has no file

protected:
    cMenuStack& Stack() { return *stack_; }
    MenuGame& Game();
    // Helpers on the widgets; an absent name does nothing, as in the game.
    // [Verified] a hidden widget is also disabled (0x00218790 shows, 0x002187c8 hides).
    void Show(const std::string& widget, bool shown);
    void Enable(const std::string& widget, bool enabled);
    void SetText(const std::string& widget, const std::string& text);
    void SetItems(const std::string& widget, const std::vector<std::string>& keys, int selection);
    void Close();
    // The text of `key` used as a format with an integer.
    std::string Format(const std::string& key, int value);

private:
    friend class cMenuStack;
    std::string name_, focus_;
    cMenu layout_;
    cMenuStack* stack_ = nullptr;
};

class cMenuStack {
public:
    // Loads the layout file of a screen (name without extension).
    using Loader = std::function<bool(const std::string& name, cMenu& menu)>;
    cMenuStack(MenuGame& game, Loader loader) : game_(game), loader_(std::move(loader)) {}

    // [Read] 0x00213950: an already open screen is not opened again; the focus goes to `gp_entry`.
    void Retranslate(const TextLibrary& before);
    cSageMenu* Open(std::unique_ptr<cSageMenu> menu);
    void Close(const std::string& name);  // [Read] 0x00213c98
    cSageMenu* Top() { return menus_.empty() ? nullptr : menus_.back().get(); }
    cSageMenu* Find(const std::string& name);
    std::vector<std::string> Names() const {  // from the bottom one to the top one
        std::vector<std::string> names;
        for (const auto& menu : menus_) names.push_back(menu->Name());
        return names;
    }
    std::size_t size() const { return menus_.size(); }

    // Pad: moves the focus (`up`, `down`, `left`, `right`), presses the focused widget, or presses one by name.
    void Move(const std::string& direction);
    void Activate();
    // The entry chosen in a drop-down of the top screen: updates the widget and calls `vf18`.
    void Select(const std::string& widget, int index);
    // Runs an action on the top screen (map cursor, entries without widget): it may close it.
    void Run(const std::function<void(cSageMenu&)>& action);
    bool Press(const std::string& widget);  // false if absent, hidden or disabled
    // Presses the pad button of a `GamepadButton` widget (`gp_button`: `y`, `start`, `left_bumper`...).
    bool Button(const std::string& button);

    void Ask(const MenuRequest& request) { requests_.push_back(request); }
    // Sounds requested by the screens (tags of the registry); the program plays them.
    void Sound(std::string tag) { sounds_.push_back(std::move(tag)); }
    std::vector<std::string> TakeSounds() { return std::exchange(sounds_, {}); }
    std::vector<MenuRequest> TakeRequests();
    MenuGame& Game() { return game_; }

private:
    void Collect();  // destroys the closed screens, outside their calls

    MenuGame& game_;
    Loader loader_;
    std::vector<std::unique_ptr<cSageMenu>> menus_, closed_;
    std::vector<MenuRequest> requests_;
    std::vector<std::string> sounds_;
    int depth_ = 0;
};

// Loader that reads `<folder>/<name>.xml`.
cMenuStack::Loader LoadFrom(const std::string& directory);

}  // namespace wargstone
