// A battle on the board: the rules belong to `BattleLoop`, the controls to `cGameMenu`; here the fighters, the playback
// of the steps of every move and the drawing.
#pragma once

#include <algorithm>
#include <deque>
#include <filesystem>
#include <map>
#include <memory>
#include <optional>
#include <string>
#include <vector>

#include "Banner.hpp"
#include "BattleLoop.hpp"
#include "BattleSetup.hpp"
#include "Effects.hpp"
#include "Graphics.hpp"
#include "cGemMovement.hpp"
#include "cHiScoreTable.hpp"
#include "menus/cGameMenu.hpp"
#include "menus/cVictoryMenu.hpp"

namespace wargstone::port {

// The parts of the 16:9 background common to battle and minigames.
void DrawWideFrame(Graphics& graphics, const std::string& sides);
void DrawWideGrid(Graphics& graphics, const std::string& back);
// A gem in the cell with its corner at (x, y); empty cells draw nothing.
void DrawGem(Graphics& graphics, Gem gem, float x, float y);
// The board (corner 312,196, cells of 50) with the offsets of the moving gems.
void DrawGems(Graphics& graphics, const cGridManager& grid, const cGemMovementManager& movements);
// The falls that lead from one board to the next.
void AddFalls(cGemMovementManager& movements, const cGridManager& before, const cGridManager& after);
// [Read] 0x001ad920: the cursor ring on the cell (x, y from 1), which spins; with the gem chosen it spins twice as fast
// and changes colour; `waiting` in the monster's turn.
void DrawRing(Graphics& graphics, int x, int y, bool picking, bool waiting, double clock, bool red = false,
              bool centred = false);

class Battle : public BattleControl {
public:
    // How the opponent is built (any monster, a quest one, defenders of a city).
    using Opponent = std::function<std::optional<Combatant>(BattleSetup&)>;
    // The battle functions of a quest (QUEST_BATTLE_CUSTOM), with its script.
    struct Lesson {
        BattleScript script;
        std::string file;
        bool tutorials = false;  // TUTORIAL_ACTIVE
    };
    // nullptr if the fighters' data do not load.
    // `monster` is the code for name, portrait and counts; `name` replaces the name if it is not empty.
    static std::unique_ptr<Battle> Create(const std::filesystem::path& data, const MenuGame& game,
                                          const SaveHero& hero, const std::string& monster, const Opponent& opponent,
                                          const std::string& name, std::uint32_t seed,
                                          const SaveHero* handicap = nullptr,  // two-player duel with "Handicap"
                                          const Lesson* lesson = nullptr,
                                          int first = -1);  // port: who starts; -1 = the game's rule

    bool Over() const override { return loop_->Over(); }
    int Current() const override { return loop_->Current(); }
    int Turn() const override { return loop_->Turn(); }
    bool Duel() const override { return duel_; }
    int Spells() const override { return static_cast<int>(Mover().spells.size()); }
    bool CanCast(int slot) override { return loop_->CanCast(slot); }
    SpellInput InputOf(int slot) const override;
    int SpellCount(bool enemy) const override { return static_cast<int>(Panel(enemy).spells.size()); }
    bool HasItem(bool enemy, int slot) const override { return !Panel(enemy).items.at(static_cast<std::size_t>(slot)).empty(); }
    int EffectCount(bool enemy) const override {
        return static_cast<int>(std::min<std::size_t>(Panel(enemy).effects.size(), 16));  // how many of them the panel shows
    }
    Action Suggest() override { return loop_->Suggest(); }
    void ShowEnemyMove(const Action& action) override;
    bool Play(const Action& action) override;

    void Update(double seconds);
    // Port: the move hint, two cells that pulse on the board as long as it stays on. To be called every frame, with
    // the real time passed: the hint fades in.
    void SetHint(bool shown, double seconds);
    bool Starting() const { return intro_ > 0; }  // "Starting game..."
    // The hints requested by the script, once the moves have been shown (`NAME arg,arg,...`).
    std::vector<std::string> TakeTutorialCalls() {
        if (Busy() || scripts_.tutorial_calls().empty()) return {};
        shown_.grid = loop_->grid();  // the script may have written it after the last step
        std::vector<std::string> calls = scripts_.tutorial_calls();
        scripts_.ClearTutorialCalls();
        return calls;
    }
    void FillLife() {  // the bars at once at their value, with the starting bonuses (siege)
        const Combatant* now[2] = {&*hero_, &*monster_};
        for (int side = 0; side < 2; ++side) {
            shown_.fighters[side].life = now[side]->life;
            shown_.fighters[side].max_life = now[side]->max_life;
            shown_life_[side] = std::max(now[side]->life, 0);
        }
    }
    void DrawBanners(Graphics& graphics) const;   // above the screen
    // Plays a tag of the registry (`snd_...`).
    void SetSound(std::function<void(const std::string&)> sound) { sound_ = std::move(sound); }
    // Two-player duel: the opponent is a hero moved by the second player, with their own name and portrait.
    void SetDuel(const SaveHero& other, const std::string& class_name);
    // The title below the board, by type of fight (0x00110918).
    void SetTitle(std::string title) { title_ = std::move(title); }
    // Port: the language changed (`before`: the previous texts).
    void Retranslate(const TextLibrary& before);
    bool Boss() const { return boss_; }
    // Seconds for each turn of the hero; 0 = no limit.
    void SetTurnSeconds(int seconds) { turn_seconds_ = seconds, time_left_ = seconds; }
    int turn_seconds() const { return turn_seconds_; }
    double time_left() const { return time_left_; }
    // Runs the count when it is the hero's turn; true if it has just expired and the turn has passed.
    bool CountDown(double seconds);
    // For the tests without a window.
    void ShowEffect(const std::string& name, int x, int y) { StartEffect(name, x, y); }
    void ShowLightning(int x1, int y1, int x2, int y2) { Lightning(x1, y1, x2, y2, 1.2f); }
    // Port addition: the 16:9 layout (WideLayout.hpp).
    void SetWide(bool wide) { wide_ = wide; }
    void SetBoss(bool boss) { boss_ = boss; }
    float LifeFraction(int side) const {
        const Combatant& c = shown_.fighters[side];
        return static_cast<float>(c.life) / static_cast<float>(std::max(c.max_life, 1));
    }
    // True while there are steps to show.
    bool Busy() const { return !frames_.empty() || movements_.Busy() || wait_ > 0 || intro_ > 0; }
    void Draw(Graphics& graphics, const cGameMenu* menu);
    // [Verified in game] leaving the battle counts it among those fought.
    void Abandon(SaveHero& hero) const;
    // When the battle is over: applies rewards and counts to the hero and returns the summary.
    BattleSummary Apply(SaveHero& hero, const ProfessionData* profession) const;
    // The ranking entry for the hero (the first player), with the score of 0x001598c0.
    HiScoreEntry ScoreEntry(int difficulty) const;
    BattleSummary DuelSummary() const;  // the end of the two-player duel: the heroes do not change

private:
    struct Floating {
        std::string text, font;
        float x = 0, y = 0;
        double age = 0;
        float rise = 50;       // points per second, downwards
        double life = 1.6;     // seconds
        bool fades = false;    // fades out in the second half
    };

    struct PendingBolt {
        std::pair<int, int> from, to;
        float seconds = 0;
    };
    struct Frame {
        BattleStep step = BattleStep::Settled;
        cGridManager grid;
        Combatant fighters[2];
        int current = 0;
        Action action;
        std::string banner;
        std::vector<std::string> sounds;
        std::vector<std::pair<std::string, std::pair<int, int>>> effects;  // name and screen point
        std::vector<Floating> messages;
        std::vector<PendingBolt> bolts;
        std::vector<LineGain> gains;
        bool destroyed = false;  // among the rewards there are gems destroyed by a script
        std::vector<std::pair<int, int>> items;  // side and slot of the activated items
        int missed[2] = {};  // turns to skip
        int resisted = 0;    // element (1..4) that resisted the spell
    };
    void ShowItems(const Frame& frame);
    void DrawResisted(Graphics& graphics) const;
    void RewardTexts(const Frame& frame);
    Battle(const MenuGame& game, std::uint32_t seed);
    // The banner of the companions that activate (0x00107c00, 0x00108030, 0x001082a8).
    struct CompanionBanner {
        std::string name, description, speech, portrait;
    };
    void DrawCompanions(Graphics& graphics);
    void Record(BattleStep step);
    int cascade_ = 0;
    bool near_death_ = false;
    Uint64 item_sound_until_ = 0;  // [Read] 0x00114688: `snd_useitem` at most every 500 ms
    void Sound(const std::string& tag) const {
        if (sound_) sound_(tag);
    }
    void SoundsFor(const Frame& frame);
    void SparkCleared(const Frame& frame);  // sparkles and trails of the removed gems
    void Show(const Frame& frame);
    void DrawPanel(Graphics& graphics, int side);
    void DrawFocus(Graphics& graphics, int side);  // the glow on the chosen entry that is not a spell
    // "More info" on the panel entries other than the spells (0x00117938, 0x00119858).
    void DrawInfoBox(Graphics& graphics, const cGameMenu& menu, int side);
    void DrawSkillsBox(Graphics& graphics, int side);
    void DrawBoard(Graphics& graphics, const cGameMenu* menu);
    void DrawCursor(Graphics& graphics, const cGameMenu& menu);
    void DrawHint(Graphics& graphics) const;
    // The rings that widen on choice and cancellation (they follow the cursor's state).
    void FollowCursor(const cGameMenu& menu);
    void CellEffect(const std::string& name, int x, int y);  // x, y from 1
    int cursor_mode_ = 0, cursor_x_ = 0, cursor_y_ = 0;
    std::string SpellName(const std::string& code) const { return game_.Text("[SPELL_" + code + "_NAME]"); }

    const MenuGame& game_;
    cDice dice_;
    ScriptHost scripts_;
    SpellTable spells_;
    std::optional<Combatant> hero_, monster_;
    std::unique_ptr<BattleLoop> loop_;
    std::string names_[2], portraits_[2], class_name_, monster_code_, pending_banner_, banner_;
    std::map<std::string, int> item_icons_, effect_icons_;
    std::map<std::string, std::pair<std::string, std::string>> effect_texts_;  // name and description keys
    int start_gold_ = 0, start_xp_ = 0;

    std::vector<CompanionBanner> companions_;
    double companion_time_ = 0;
    std::deque<Frame> frames_;
    Frame shown_;
    cGemMovementManager movements_;
    std::vector<Floating> floating_;
    Action last_action_;
    std::function<void(const std::string&)> sound_;
    std::vector<std::string> pending_sounds_;
    std::vector<std::pair<std::string, std::pair<int, int>>> pending_effects_;
    std::vector<Floating> pending_messages_;
    std::vector<LineGain> pending_gains_;  // DESTROY_GEM rewards, for the next frame
    std::vector<PendingBolt> pending_bolts_;
    std::unique_ptr<Effects> effects_;
    std::unique_ptr<Effects> grid_effects_;  // in 16:9, those on the board: they are enlarged with it
    bool wide_ = false;
    // Effects requested in 4:3 coordinates.
    void StartEffect(const std::string& name, int x, int y);
    void Lightning(int x1, int y1, int x2, int y2, float seconds);
    void Trail(const std::string& name, float x1, float y1, float x2, float y2, double seconds);
    SDL_FPoint Placed(float x, float y) const;
    void DrawWideBackdrop(Graphics& graphics) const;
    int turn_owner_ = -1;
    double landing_ = 0;  // so as not to overlap the gem thuds
    // Who commands the buttons now: in the two-player duel the side on turn, otherwise the hero.
    const Combatant& Mover() const { return duel_ && loop_->Current() == 1 ? *monster_ : *hero_; }
    int MoverSide() const { return duel_ && shown_.current == 1 ? 1 : 0; }
    // The fighter of the mover or their opponent.
    const Combatant& Panel(bool enemy) const {
        return enemy != (duel_ && loop_->Current() == 1) ? *monster_ : *hero_;
    }
    bool duel_ = false;
    int rival_gold_ = 0, rival_xp_ = 0;  // those of the second hero at the start of the duel
    int selected_side_ = -1, selected_slot_ = -1;  // the chosen row in the lists
    std::optional<cGameMenu::Part> focus_part_;  // or the other panel entry with the focus, with its index
    int focus_index_ = 0;
    std::string title_;
    std::string second_class_;
    bool boss_ = false;
    int turn_seconds_ = 0;
    double time_left_ = 0;
    double wait_ = 0, banner_time_ = 0, clock_ = 0;
    std::vector<Banner> banners_;
    std::optional<BestMove> hint_;
    float hint_fade_ = 0;  // 0..1, how much of the hint shows
    struct Resisted {
        int element = 0, side = 0;
        double age = 0;
    };
    std::vector<Resisted> resisted_;
    int resisted_frame_ = 0;  // to put in the next step
    double intro_ = 0;
    double shown_life_[2] = {};  // the bar chases the true value
    std::vector<std::pair<int, int>> pending_items_;
};

}  // namespace wargstone::port
