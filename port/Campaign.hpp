// The campaign: the map with the cursor, the place menu, travel with encounters, quests and sieges. The rules belong to
// `decomp/` (WorldMap, QuestWorld, QuestHost, Quests); here the connection and the drawing.
#pragma once

#include <deque>
#include <filesystem>
#include <functional>
#include <map>
#include <memory>
#include <string>
#include <vector>

#include "Audio.hpp"
#include "Battle.hpp"
#include "CityMenu.hpp"
#include "Graphics.hpp"
#include "MapView.hpp"
#include "Remaster.hpp"
#include "QuestHost.hpp"
#include "Scene.hpp"
#include "WorldMap.hpp"
#include "cConversation.hpp"
#include "menus/cSageMenu.hpp"

namespace wargstone {
class cCampaignPopupMenu;
}

namespace wargstone::port {

class Campaign {
public:
    struct Program {
        cMenuStack& stack;
        MenuGame& game;
        std::filesystem::path data;  // the folder with pak/ and lua_src/
        const WorldMap& map;
        TextLibrary& texts;  // those of quests and dialogues are added to it
        std::function<void()> save;
        // Starts a battle; when the end screen is closed it calls `done` with the outcome.
        std::function<void(int hero, const std::string& monster, Battle::Opponent opponent, const std::string& name,
                           std::function<void(bool)> done, const std::string& title)>
            fight;
        // The capture trial; at the end it goes back to the map and `done` arrives.
        std::function<void(int hero, const std::string& monster, std::function<void(bool)> done)> capture;
        std::function<void(const std::string& file)> voice;  // voice of a scene; empty stops it
        std::function<void(const std::string& tag)> sound;
        // The quest's battle functions (the lessons) for the next `fight`.
        std::function<void(const BattleScript& script, const std::string& file)> lesson;
        std::function<bool(const std::string& name)> tutorial;  // opens the hint; false if it does not appear
        std::function<bool()> tutorial_visible;                 // the quest waits for it to close
    };

    explicit Campaign(Program program);

    bool active() const { return hero_ >= 0; }
    void Start(int hero);  // "Quest": opens the map
    // Illustrated scene in progress: map and quest wait.
    bool playing_scene() const { return slides_ != nullptr; }
    void PlayScene(const std::string& file);  // `Assets\CutScenes\X.xml`
    // For the tests without a window: moves the hero to a place on the map.
    void Teleport(const std::string& place);
    // The road encounter with a given enemy; without a journey in progress it serves for the tests.
    void Meet(const std::string& monster, bool scale);
    // For the tests without a window: makes monster `code` appear or disappear on its road.
    void SetExperience(int value);  // tests: one step from the next level
    void ToggleEncounter(const std::string& code);
    void Stop();           // exit towards the menus
    void Resume();         // after a battle, back on the map
    void CompleteQuest(const std::string& code);  // QUEST_COMPLETE of the hints

    // The requests of the screens that concern the campaign; false if not its own.
    bool Handle(const MenuRequest& request);
    // Keys on the map, on the place menu and in dialogues; false if they go to the screens.
    bool Key(const std::string& key);
    // True while the arrows of the quests are on the map (R1): there is something to back out of.
    bool ChoosingQuest() const { return quest_focus_ >= 0; }
    // The push of d-pad and stick on the map, while held (6 = the d-pad fully).
    void Steer(float x, float y) { steer_x_ = x, steer_y_ = y; }
    // Port (mouse): the pointer on the map (see MapView::Point) and on the place menu, at points of the screen.
    void PointMap(float x, float y, bool over_ui) {
        if (quest_focus_ < 0) view_.Point(x, y, over_ui);  // while choosing the quests the cursor stays
    }
    // While travelling, or while a quest speaks, the map takes no commands.
    bool Busy() const { return journey_ || quest_ || walk_ < 1 || intro_then_; }
    // True if (x, y) is on the place menu or within `margin` of it.
    bool InPopup(Graphics& graphics, const cCampaignPopupMenu& popup, float x, float y, float margin);
    void ReleaseMap() { view_.Release(); }
    // True if (x, y) is on an entry of the place menu, which becomes the chosen one.
    bool PointPopup(Graphics& graphics, const cCampaignPopupMenu& popup, float x, float y);
    void Update(double seconds);
    // Drawing below the screens (map) and above (place menu, dialogue).
    void DrawMap(Graphics& graphics);
    void SetWide(bool wide) { view_.SetWide(wide); }
    void SetGlowPath(bool glow) { view_.SetGlowPath(glow); }  // port: "Improved path"
    // Port: the dialogue across the whole 16:9 width; with `remaster` the enlarged backgrounds, if present.
    void SetWideDialogs(bool wide, const Remaster* remaster) { wide_dialogs_ = wide, remaster_ = remaster; }
    void SetWideScenes(bool wide) { wide_scenes_ = wide; }  // the story scenes, with the same `remaster`
    // Whether the top box (`right`: the quest one) must let the map below show through.
    bool MapUnder(const SDL_FRect& area, bool right) const {
        return !(right && quest_focus_ >= 0) && view_.Under(area);  // while choosing the quests it stays solid
    }
    void DrawOverlay(Graphics& graphics);
    // `img_questpic`: the date and the quests in progress.
    void DrawQuests(Graphics& graphics, const SDL_FRect& area);
    void DrawPopup(Graphics& graphics, const cCampaignPopupMenu& popup);  // the place menu

    QuestStatus Status(int hero, const std::string& quest);
    std::vector<PlaceQuest> QuestActions(int hero, const std::string& place);

private:
    SaveHero& Hero() { return program_.game.heroes.at(static_cast<std::size_t>(hero_)); }
    std::unique_ptr<QuestHost> Host(const std::string& code, int hero);  // loaded and with its state
    QuestContext Context(int hero) const;
    std::unique_ptr<QuestHost> Spare(const std::string& code, int hero);  // loaded, without state
    void StoreState(QuestHost& host, const std::string& code);
    void DropState(const std::string& code);
    void Rebuild(const std::string& code, QuestHost* host, bool keep);  // rewrites the state stream
    std::vector<std::string> ActiveQuests(const SaveHero& hero) const;
    void Run(const std::string& code, const std::function<void(QuestHost&)>& event);
    void Siege(const std::string& city);
    void SeekRune(const std::string& place);
    void Meet();  // the enemy blocking the way
    void Pump();                      // the next request of the script or the next leg of the journey
    void Serve(const QuestRequest& request);
    void Converse(const QuestRequest& request);
    void Travel(const std::string& destination);
    void Walk();
    void Head();
    void Point(const std::string& place);
    void Mark();  // recomputes quest signals and goals
    void UpdateProgress();  // the saved percentage of every quest in progress
    std::string PlaceName(const std::string& code) const;
    std::string DateText(int date) const;  // "Sunday, 1st of Burning Star, 3900"

    Program program_;
    cMenuStack& stack_;
    int hero_ = -1;
    std::string pointed_;
    MapView view_;
    bool wide_dialogs_ = false;
    bool wide_scenes_ = false;
    const Remaster* remaster_ = nullptr;
    MapMarks marks_;
    bool marked_ = false;
    std::vector<Rumor> rumors_;
    float steer_x_ = 0, steer_y_ = 0;
    float angle_ = 3.14159265f;  // of the walking hero
    std::map<std::string, QuestData> quests_;
    EncounterTable encounters_;
    ItemTable items_;

    // The quest that is speaking; `order_` are the quests in progress in the order of the saved values.
    std::unique_ptr<QuestHost> quest_;
    std::string quest_code_, location_;
    std::string fresh_;  // the quest just accepted: still without values in the state stream
    std::vector<std::string> order_;

    // The journey in progress: the marker goes from (x0, y0) to (x1, y1).
    std::unique_ptr<QuestHost> road_;
    std::unique_ptr<Journey> journey_;
    float x0_ = 0, y0_ = 0, x1_ = 0, y1_ = 0;
    double walk_ = 1;  // 0..1
    double leg_seconds_ = 0.5;
    bool meeting_ = false;  // on reaching mid-leg there is an encounter
    std::string revolt_;    // rebelled city to announce with the message
    double revolt_wait_ = 0;
    // The crest that precedes a fight: it scrolls for 2.4 seconds, then `intro_then_` opens the enemy's sheet.
    std::function<void()> intro_then_;
    double intro_time_ = 0;
    void Intro(std::function<void()> then);
    void DrawIntro(Graphics& graphics);
    struct PopupBox {
        float x = 0, y = 0, width = 0;
        std::vector<float> rows;  // top of every entry, 30 points high
    };
    PopupBox PopupPlace(Graphics& graphics, const cCampaignPopupMenu& popup);
    std::deque<std::string> entered_;  // quests to notify of the arrival

    // Place menu and dialogue.
    int popup_choice_ = 0;
    // Quest mode of the map (R1): chosen row, or -1; `arrows_` are the directions to indicate.
    int quest_focus_ = -1;
    std::vector<float> arrows_;
    void ShowArrows(int focus);
    void DropScene();  // skipped or abandoned: its voice stops with it
    std::unique_ptr<Scene> slides_;
    std::unique_ptr<cConversation> scene_;  // copy for background and portraits
    std::string scene_place_;               // the place written at the top
};

}  // namespace wargstone::port
