// The menu of a place on the map and the Tavern entries. Our names; the labels are the game's. Evidence:
// docs/public/TECHNICAL_NOTES.md
#pragma once

#include <string>
#include <vector>

#include "HeroSave.hpp"
#include "RuneKeeper.hpp"
#include "WorldMap.hpp"

namespace wargstone {

struct Rumor {
    enum class Condition { None, Rumor, Quest, Level, Gold, Item };
    std::string code;
    std::string city;  // empty: anywhere
    bool sticky = false;
    int cost = 0;
    Condition condition = Condition::None;
    std::string data;  // entry, quest, item or number required
};
// Assets/Rumors/*.xml, in code order.
std::vector<Rumor> LoadRumors(const std::string& directory);

// [Read] 0x0017d9f8: the entries of that place not yet heard, with their condition met; in a city only if it is not in
// revolt and the hero has its level.
std::vector<const Rumor*> RumorsAt(const SaveHero& hero, const std::vector<Rumor>& rumors, const WorldMap& map,
                                   const std::string& place);
// [Read] 0x001586e8 and 0x0018cd70: you pay and the entry goes to the head of the list, after the fixed ones (at most
// three) if it is not fixed. False if the gold is not enough or it is already known.
bool HearRumor(SaveHero& hero, const Rumor& rumor);

enum class PlaceAction {
    Citadel,    // [YOURCASTLE]
    Siege,      // [SIEGE]
    GetQuests,  // [GETQUESTS]
    Tavern,     // [TAVERN]
    Shop,       // [SHOP]
    Inventory,  // [HEROINVENTORY]
    QuestStep,  // the action of a quest in progress (OnQueryAction)
    SeekRune,   // [SEARCHFORRUNES]
};
// [Read] 0x00172e28: the menu entries in the game's order, without "Cancel". `quest_step` says whether a quest in
// progress has something to do here.
std::vector<PlaceAction> PlaceActions(const SaveHero& hero, const WorldMap& map, const std::vector<Rumor>& rumors,
                                      const std::vector<RuneSite>& runes, const std::string& place, bool quest_step);

}  // namespace wargstone
