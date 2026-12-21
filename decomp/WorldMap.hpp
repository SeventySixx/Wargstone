// The world map and travel: places, roads, path, days, incomes and encounters. Our names. Evidence:
// docs/public/TECHNICAL_NOTES.md
#pragma once

#include <map>
#include <optional>
#include <string>
#include <vector>

#include "BattleSetup.hpp"
#include "HeroSave.hpp"
#include "QuestHost.hpp"

namespace wargstone {

enum class PlaceKind { City, Ruin, Waypoint };

struct MapPlace {
    PlaceKind kind = PlaceKind::Waypoint;
    int x = 0, y = 0;
    bool visible = false;  // without an entry in the save
    int level = 0;         // city: minimum hero level to go there
    int income = 0;        // city: monthly income if conquered
    std::vector<std::string> items, spells;  // city: those of its defenders
};

struct WorldMap {
    std::map<std::string, MapPlace> places;
    std::vector<std::pair<std::string, std::string>> roads;
};
// `assets` is the folder "analysis/pak/Assets".
WorldMap LoadWorldMap(const std::string& assets);

// [Read] 0x001703b8: the save entry (byte 7) counts, otherwise the file; an open or completed ruin is visible.
bool PlaceVisible(const SaveHero& hero, const WorldMap& map, const std::string& code);
// [Read] 0x00174048: A* among visible places, with straight-line distance as cost. Returns the places to cross,
// destination included; empty if it cannot be reached.
std::vector<std::string> FindPath(const SaveHero& hero, const WorldMap& map, const std::string& from,
                                  const std::string& to);
// [Read] 0x001dac38: days of a road, one every 40 points of length and at least one.
int RoadDays(const WorldMap& map, const std::string& a, const std::string& b);
// [Read] 0x0016b7e0: with a mount the days become `days + 1 - speed`, at least one.
int TravelDays(int road_days, bool mounted, int mount_speed);
// [Read] 0x0018de18: advances the date; when the month changes the conquered cities accumulate the income (+50% with
// building
// 7) and each may rebel (0.5%, half with building 6). Returns the rebelled city, if any.
std::string AdvanceDays(SaveHero& hero, const WorldMap& map, int days, cDice& dice);

// The siege: a battle (type 6) against the city's defenders.
// [Read] 0x00172e28: a city in revolt can always be reconquered; one never taken requires building 4 of the citadel.
// Closed cities (state 3 and 4) cannot be besieged.
bool CanSiege(const SaveHero& hero, const WorldMap& map, const std::string& city);
// [Read] 0x00166268: the MCIT monster at its base level, with the city's items and spells. [Verified] in game.
std::optional<Combatant> CityDefenders(BattleSetup& setup, const WorldMap& map, const std::string& city);
// [Read] 0x00165bc8 and 0x0018c1c0: the city's entry records the outcome; the state goes back to 0 and the income is
// reset.
void ResolveSiege(SaveHero& hero, const std::string& city, bool won);

// A journey to a place, one leg at a time. `host` provides hero, encounter scripts and dice.
class Journey {
public:
    enum class Event {
        Encounter,  // halfway along the leg: fight, then Resolve
        Reached,    // arrival at a place (the caller notifies the quests: OnEnterLocation)
        Done,
    };
    struct Step {
        Event event = Event::Done;
        std::string place;      // Reached
        std::string encounter;  // Encounter
        int days = 0;           // Reached
        int income = 0;         // Reached: gold collected in the city
        std::string revolt;     // Reached: city rebelled, which interrupts the journey
        std::vector<std::string> accrued;  // Reached: cities where an income matured with the new month
    };

    // [Read] 0x00135690: false if there is no path or the city requires a higher level.
    Journey(QuestHost& host, const WorldMap& map, const std::string& destination, int mount_speed);
    bool valid() const { return !path_.empty(); }
    const std::vector<std::string>& path() const { return path_; }

    Step Next();
    // Outcome of the encounter: the script (OnComplete) makes you go on or turn back. Whoever turns back spends no
    // days.
    void Resolve(bool won);
    // [Read] 0x00163188: after a leg, at most one encounter appears or disappears.
    void RollEncounters(const std::string& from, const std::string& to);

private:
    QuestHost& host_;
    const WorldMap& map_;
    std::vector<std::string> path_;
    std::string from_, encounter_;
    std::size_t next_ = 0;
    int mount_speed_;
    bool halfway_done_ = false, turned_back_ = false, stopped_ = false;
};

}  // namespace wargstone
