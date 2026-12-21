// The world map: tiles, roads, places, animated figures, quest signals, particles, cursor and scrolling. The campaign
// state comes from `Campaign`; the rules are in docs/public/TECHNICAL_NOTES.md.
#pragma once

#include <filesystem>
#include <functional>
#include <map>
#include <random>
#include <set>
#include <string>
#include <vector>

#include "Graphics.hpp"
#include "WorldMap.hpp"
#include "cParticleSystem.hpp"
#include "cSprite.hpp"
#include "menus/cSageMenu.hpp"

namespace wargstone::port {

// The city signals, with the numbers of 0x001d9550.
enum class MapMarker { None, Main, Side, Again, Locked, Rumor };

// What changes with the quests: computed by the campaign, not every frame.
struct MapMarks {
    std::map<std::string, MapMarker> cities;
    std::set<std::string> targets;  // places with a quest step to carry out
};

class MapView {
public:
    explicit MapView(const std::filesystem::path& data);

    // Port addition: in 16:9 more map is visible on both sides, with the same centre.
    void SetWide(bool wide);
    // Port addition ("Improved path"): the indicated path is a trail of globes and sparks that flows from the hero to
    // the destination, in place of the thick line.
    void SetGlowPath(bool glow) { glow_path_ = glow; }
    float Width() const { return 1024 + extra_; }
    // True if the cursor or the hero fall under the `area` box of the screen (in 16:9 it becomes transparent).
    bool Under(const SDL_FRect& area) const;

    // The map opens (or the hero is moved): camera and cursor on the place.
    void Open(const WorldMap& map, const std::string& place);
    // Advances animations and particles; `x`, `y` are the push of d-pad and stick (6 = the d-pad).
    void Advance(double seconds, const SaveHero& hero, const WorldMap& map, const MapMarks& marks);
    void Steer(double seconds, float x, float y, const SaveHero& hero, const WorldMap& map);
    // Port (mouse): the cursor goes under the pointer, at a point of the screen, and stays there until a push of pad or
    // keyboard; at the edges of the screen the map scrolls. `over_ui`: the pointer is on a box or a button, so there is
    // no circle and no place under it. `Release`: the window is no longer in use, the scrolling stops.
    void Point(float x, float y, bool over_ui);
    void Release() { scroll_ = false; }
    // While travelling the camera follows the hero ([Hypothesis]).
    // Where a point of the map falls on the screen.
    SDL_FPoint Screen(float x, float y) const { return {x - camera_x_, y - camera_y_}; }
    void Follow(float x, float y);
    float Extra() const { return extra_; }  // the extra width in 16:9

    // The sounds of the effects that started (`snd_...`), to be played.
    std::vector<std::string> TakeSounds() { return std::exchange(sounds_, {}); }
    // Particle on a place, with an optional rising writing ([Read] 0x0018de18, 0x0016bc20).
    void Notify(const std::string& effect, const std::string& place, std::string text = {},
                std::string font = {}) {
        notices_.push_back({effect, place, std::move(text), std::move(font)});
    }

    // The place under the cursor, or empty.
    std::string Hovered(const SaveHero& hero, const WorldMap& map) const;

    struct Walker {
        float x = 0, y = 0, angle = 3.14159265f;  // facing south when still
    };
    // `route`: the path to highlight, with the places in order; `travelling`: the hero is travelling; `ahead`:
    // has not reached the first place of the path yet.
    void Draw(Graphics& graphics, const SaveHero& hero, const WorldMap& map, const MapMarks& marks,
              const Walker& walker, const std::vector<std::string>& route, bool travelling,
              bool ahead, const std::string& hovered, const std::function<std::string(const std::string&)>& name);
    void DrawCursor(Graphics& graphics) const;
    // The arrows of the chosen quest, around the hero's place (x, y).
    void DrawArrows(Graphics& graphics, float x, float y, const std::vector<float>& angles) const;
    // The little figure of the pointed place, for the sheet at the top right.
    void DrawPicture(Graphics& graphics, const std::string& code, float x, float y) const;

private:
    struct CityLook {
        int state = 2;  // 1 too high, 2 free, 3 taken, 4 in revolt
        bool castle = false;  // with the citadel: the big castle
    };
    CityLook Look(const SaveHero& hero, const WorldMap& map, const std::string& code) const;
    SDL_FRect Area(const SaveHero& hero, const WorldMap& map, const std::string& code) const;
    void Figure(Graphics& graphics, const std::string& id, SpriteAnimationType type, float x, float y, float angle);
    std::string MonsterSprite(const std::string& monster);
    void ClampCamera();
    void CursorToPointer() {
        if (pointed_) cursor_x_ = camera_x_ + pointer_x_, cursor_y_ = camera_y_ + pointer_y_;
    }
    void DrawGlowPath(Graphics& graphics, const std::vector<SDL_FPoint>& points) const;
    void Announce(const SaveHero& hero, const WorldMap& map, int now);

    std::filesystem::path assets_;
    std::map<std::string, cSpriteData> sprites_;
    std::map<std::string, int> city_types_, ruin_icons_, waypoint_types_, pictures_;
    std::map<std::string, std::vector<std::string>> hero_sprites_;  // profession -> figure of each portrait
    std::map<std::string, std::string> encounter_sprites_, monster_sprites_;
    std::map<std::string, std::pair<std::string, std::string>> encounter_roads_;
    std::mt19937 random_{7};
    cParticleSystem particles_;
    struct Notice {
        std::string effect, place, text, font;
        float x = 0, y = 0;
        int start = 0;
    };
    std::vector<Notice> notices_, rising_;  // waiting and visible
    int now_ = 0;
    std::map<std::string, int> emitters_;  // key (place and slot) -> lit emitter
    // Monsters and ruins already seen, to notice who appears or disappears.
    std::u16string announced_hero_;
    std::set<std::string> announced_monsters_, announced_ruins_;
    std::vector<std::string> sounds_;
    double time_ = 0;
    bool glow_path_ = false;
    float extra_ = 0;  // how much wider than 1024 the view is
    float camera_x_ = 0, camera_y_ = 0;  // point of the map in the corner of the screen
    float cursor_x_ = 0, cursor_y_ = 0;  // point of the map
    float hero_x_ = 0, hero_y_ = 0;      // where the hero was drawn, on the map
    bool pointed_ = false, scroll_ = false, over_ui_ = false;  // port: the mouse holds the cursor, at (pointer_x_, pointer_y_)
    float pointer_x_ = 0, pointer_y_ = 0;
};

}  // namespace wargstone::port
