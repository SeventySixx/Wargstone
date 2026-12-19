#include "WorldMap.hpp"

#include <algorithm>
#include <cmath>
#include <cstdlib>
#include <filesystem>
#include <set>

#include "BinaryXml.hpp"
#include "QuestWorld.hpp"

namespace wargstone {

namespace {

constexpr int kSiegeBuilding = 4, kRevoltBuilding = 6, kIncomeBuilding = 7;
constexpr int kMonth = 30, kYear = 360;

int Int(const XmlElement& element, const char* name) { return std::atoi(element.Attribute(name).c_str()); }

int Distance(const MapPlace& a, const MapPlace& b) {
    const int dx = a.x - b.x, dy = a.y - b.y;
    return static_cast<int>(std::sqrt(static_cast<float>(dx * dx + dy * dy)));
}

std::string Code(const std::uint8_t* bytes) { return {bytes, bytes + 4}; }

}  // namespace

WorldMap LoadWorldMap(const std::string& assets) {
    WorldMap map;
    std::error_code error;
    for (const char* folder : {"/Cities", "/Ruins"}) {
        for (const auto& file : std::filesystem::directory_iterator(assets + folder, error)) {
            if (file.path().extension() != ".xml") continue;
            const auto document = LoadBinaryXml(file.path().string());
            if (!document) continue;
            const bool city = std::string(folder) == "/Cities";
            const XmlElement* root = document->Child(city ? "City" : "Ruin");
            const XmlElement* data = root ? root->Child("Data") : nullptr;
            if (!data) continue;  // Roads.xml and Waypoints.xml have another root
            MapPlace place{city ? PlaceKind::City : PlaceKind::Ruin, Int(*data, "x"), Int(*data, "y"),
                           data->Attribute("visible") == "yes", city ? Int(*data, "level") : 0,
                           city ? Int(*data, "income") : 0, {}, {}};
            for (const XmlElement& e : root->children) {
                if (e.name == "Item") place.items.push_back(e.Attribute("tag"));
                if (e.name == "Spell") place.spells.push_back(e.Attribute("tag"));
            }
            map.places[root->Attribute("id")] = place;
        }
    }
    const auto waypoints = LoadBinaryXml(assets + "/Cities/Waypoints.xml");
    if (const XmlElement* root = waypoints ? waypoints->Child("Waypoints") : nullptr) {
        for (const XmlElement& w : root->children) {
            map.places[w.Attribute("id")] = {PlaceKind::Waypoint, Int(w, "x"), Int(w, "y"),
                                             w.Attribute("visible") == "yes", 0, 0, {}, {}};
        }
    }
    const auto roads = LoadBinaryXml(assets + "/Cities/Roads.xml");
    if (const XmlElement* root = roads ? roads->Child("Roads") : nullptr) {
        for (const XmlElement& road : root->children) {
            map.roads.emplace_back(road.Attribute("start"), road.Attribute("end"));
        }
    }
    return map;
}

bool PlaceVisible(const SaveHero& hero, const WorldMap& map, const std::string& code) {
    const auto place = map.places.find(code);
    if (place == map.places.end()) return false;
    for (const SaveBytes<12>& entry : hero.places) {
        if (Code(entry.data()) == code) return entry[7] != 0;
    }
    if (place->second.kind == PlaceKind::Ruin) {
        for (const auto* list : {&hero.ruins, &hero.more_ruins}) {
            for (const SaveBytes<20>& entry : *list) {
                if (Code(entry.data()) == code) return true;
            }
        }
    }
    return place->second.visible;
}

std::vector<std::string> FindPath(const SaveHero& hero, const WorldMap& map, const std::string& from,
                                  const std::string& to) {
    if (from == to || !PlaceVisible(hero, map, from) || !PlaceVisible(hero, map, to)) return {};
    // The search starts from the destination, so the parents give the path already in marching order.
    struct Node {
        int cost = 0, estimate = 0;
        std::string parent;
    };
    std::map<std::string, Node> nodes{{to, {0, Distance(map.places.at(to), map.places.at(from)), ""}}};
    std::vector<std::string> open{to};
    std::set<std::string> closed;
    while (!open.empty()) {
        const auto best = std::min_element(open.begin(), open.end(), [&](const std::string& a, const std::string& b) {
            return nodes[a].estimate < nodes[b].estimate;
        });
        const std::string current = *best;
        if (current == from) {
            std::vector<std::string> path;
            for (std::string step = nodes[from].parent; !step.empty(); step = nodes[step].parent) path.push_back(step);
            return path;
        }
        open.erase(best);
        closed.insert(current);
        for (const auto& [a, b] : map.roads) {
            const std::string next = a == current ? b : b == current ? a : "";
            if (next.empty() || closed.count(next) || !PlaceVisible(hero, map, next)) continue;
            const int cost = nodes[current].cost + Distance(map.places.at(current), map.places.at(next));
            const bool known = nodes.count(next) != 0;
            if (known && nodes[next].cost <= cost) continue;
            if (!known) open.push_back(next);
            nodes[next] = {cost, cost + Distance(map.places.at(next), map.places.at(from)), current};
        }
    }
    return {};
}

int RoadDays(const WorldMap& map, const std::string& a, const std::string& b) {
    return std::max(1, Distance(map.places.at(a), map.places.at(b)) / 40);
}

int TravelDays(int road_days, bool mounted, int mount_speed) {
    return mounted ? std::max(1, road_days + 1 - mount_speed) : road_days;
}

std::string AdvanceDays(SaveHero& hero, const WorldMap& map, int days, cDice& dice) {
    const std::int32_t before = hero.date;
    hero.date = static_cast<std::int32_t>(std::min<std::int64_t>(std::int64_t{before} + days, 2000000000));
    if (before % kYear / kMonth == hero.date % kYear / kMonth) return "";
    // Place entries: byte 4 conquered, byte 5 rebelled, byte 6 state, byte 8-9 income to collect.
    const auto earns = [](const SaveBytes<12>& e) { return e[4] != 0 && e[5] == 0 && e[6] != 1; };
    for (SaveBytes<12>& entry : hero.places) {
        const auto city = map.places.find(Code(entry.data()));
        if (!earns(entry) || city == map.places.end() || city->second.kind != PlaceKind::City) continue;
        int income = city->second.income;
        if (hero.buildings[kIncomeBuilding]) income += income / 2;
        if (income > (entry[8] | entry[9] << 8)) {
            entry[8] = static_cast<std::uint8_t>(income);
            entry[9] = static_cast<std::uint8_t>(income >> 8);
        }
    }
    const int chance = hero.buildings[kRevoltBuilding] ? 25 : 50;  // out of 10000
    for (SaveBytes<12>& entry : hero.places) {
        if (!earns(entry) || dice.Roll(1, 10000) > chance) continue;
        entry[5] = 1;
        entry[8] = entry[9] = 0;
        return Code(entry.data());
    }
    return "";
}

bool CanSiege(const SaveHero& hero, const WorldMap& map, const std::string& city) {
    const auto place = map.places.find(city);
    if (place == map.places.end() || place->second.kind != PlaceKind::City) return false;
    SaveBytes<12> entry{};
    for (const SaveBytes<12>& e : hero.places) {
        if (Code(e.data()) == city) entry = e;
    }
    if (entry[6] == 3 || entry[6] == 4) return false;
    if (entry[5]) return true;
    return !entry[4] && hero.buildings[kSiegeBuilding];
}

std::optional<Combatant> CityDefenders(BattleSetup& setup, const WorldMap& map, const std::string& city) {
    const auto place = map.places.find(city);
    if (place == map.places.end() || place->second.kind != PlaceKind::City) return std::nullopt;
    const auto data = LoadMonsterData(setup.data_dir() + "/Monsters/MCIT.xml");
    if (!data) return std::nullopt;
    return setup.Monster("MCIT", data->base_level, false, place->second.items, place->second.spells);
}

void ResolveSiege(SaveHero& hero, const std::string& city, bool won) {
    SetVisible(hero, city, true);  // creates the entry, if missing
    for (SaveBytes<12>& entry : hero.places) {
        if (Code(entry.data()) != city) continue;
        entry[4] = won;
        if (won) entry[5] = 0;
        entry[6] = 0;
        entry[8] = entry[9] = 0;
    }
}

Journey::Journey(QuestHost& host, const WorldMap& map, const std::string& destination, int mount_speed)
    : host_(host), map_(map), from_(host.hero().location), mount_speed_(mount_speed) {
    const auto place = map.places.find(destination);
    if (place == map.places.end()) return;
    if (place->second.kind == PlaceKind::City && host.hero().level < place->second.level) return;
    path_ = FindPath(host.hero(), map, from_, destination);
}

Journey::Step Journey::Next() {
    Step step;
    if (stopped_ || next_ >= path_.size()) return step;
    SaveHero& hero = host_.hero();
    const std::string to = turned_back_ ? from_ : path_[next_];
    if (!halfway_done_) {
        halfway_done_ = true;
        encounter_ = EncounterAt(hero, host_.context().encounters, from_, to);
        if (!encounter_.empty()) {
            host_.CallEncounter(encounter_, "OnExecute", std::nullopt);
            step.event = Event::Encounter;
            step.encounter = encounter_;
            return step;
        }
    }
    step.event = Event::Reached;
    step.place = to;
    if (!turned_back_) {
        const bool mounted = hero.mount >= 0 && hero.mount < static_cast<std::int32_t>(hero.mounts.size());
        step.days = TravelDays(RoadDays(map_, from_, to), mounted, mount_speed_);
        std::map<std::string, int> owed;
        for (const SaveBytes<12>& e : hero.places) owed[Code(e.data())] = e[8] | e[9] << 8;
        step.revolt = AdvanceDays(hero, map_, step.days, host_.dice());
        for (const SaveBytes<12>& e : hero.places) {
            if ((e[8] | e[9] << 8) > owed[Code(e.data())]) step.accrued.push_back(Code(e.data()));
        }
    }
    for (SaveBytes<12>& entry : hero.places) {  // [Read] 0x0016bc20: the income is collected by passing through
        const int pending = entry[8] | entry[9] << 8;
        if (Code(entry.data()) != to || pending <= 0 || map_.places.at(to).kind != PlaceKind::City) continue;
        const int before = hero.gold;
        host_.RewardGold(pending);
        step.income = hero.gold - before;
        entry[8] = entry[9] = 0;
    }
    hero.location = to;
    ++next_;
    stopped_ = turned_back_ || !step.revolt.empty();
    if (!stopped_ && next_ < path_.size()) RollEncounters(from_, to);
    from_ = to;
    halfway_done_ = false;
    return step;
}

void Journey::Resolve(bool won) {
    if (encounter_.empty()) return;
    // QUEST_ENCOUNTER_CONTINUE or QUEST_ENCOUNTER_TURNBACK; without an answer the journey goes on.
    turned_back_ = host_.CallEncounter(encounter_, "OnComplete", won ? 1 : 0) < 0;
    encounter_.clear();
}

void Journey::RollEncounters(const std::string& from, const std::string& to) {
    const EncounterTable& table = host_.context().encounters;
    if (table.empty()) return;
    std::vector<std::pair<std::string, wargstone::Encounter>> all(table.begin(), table.end());
    SaveHero& hero = host_.hero();
    const std::size_t first = static_cast<std::size_t>(host_.dice().Roll(1, static_cast<int>(all.size())) - 1);
    for (std::size_t i = 0; i < all.size(); ++i) {
        const auto& [code, road] = all[(first + i) % all.size()];
        if (road.start == from || road.end == from || road.start == to || road.end == to) continue;
        const bool active = std::find(hero.encounters.begin(), hero.encounters.end(), code) != hero.encounters.end();
        if (!active) {
            if (!EncounterAt(hero, table, road.start, road.end).empty()) continue;
            if (!PlaceVisible(hero, map_, road.start) || !PlaceVisible(hero, map_, road.end)) continue;
        }
        if (host_.CallEncounter(code, active ? "OnQueryDisappearance" : "OnQueryAppearance", std::nullopt) != 1) continue;
        host_.CallEncounter(code, active ? "OnDisappear" : "OnAppear", std::nullopt);
        return;
    }
}

}  // namespace wargstone
