// The effects of the QUEST_* functions on the save that concern map, ruins, encounters and possessions. Our names.
#pragma once

#include <map>
#include <string>
#include <vector>

#include "HeroSave.hpp"

namespace wargstone {

struct Encounter {
    std::string start, end;  // the two places of the road (Assets/Encounters, Location element)
};
using EncounterTable = std::map<std::string, Encounter>;
// Reads all the .xml files of the folder.
EncounterTable LoadEncounters(const std::string& directory);

// Places (+0x110, 12 bytes): code, two bytes, state of the city (byte 6), visible (byte 7).
void SetVisible(SaveHero& hero, const std::string& place, bool visible);  // 0x00171b00
bool IsVisible(const SaveHero& hero, const std::string& place);           // 0x00171ef8
void SetCityStatus(SaveHero& hero, const std::string& city, int status);  // 0x001ccd98

// Open ruins (+0x1f4) and completed ones (+0x204, at most 3): code, number, times to do, -1, completed.
void AddRuin(SaveHero& hero, const std::string& code);     // 0x00172038
void FinishRuin(SaveHero& hero, const std::string& code);  // 0x00172390
int RuinCount(const SaveHero& hero, const std::string& code);

// Encounters on the roads (+0x214).
void AddEncounter(SaveHero& hero, const std::string& code);  // 0x001726e8
// [Read] 0x00172bf8: the first active encounter on the road between the two places, in either direction; empty if there
// is none.
std::string EncounterAt(const SaveHero& hero, const EncounterTable& table, const std::string& a, const std::string& b);
void RemoveEncounter(SaveHero& hero, const std::string& code);

bool HasItem(const SaveHero& hero, const std::string& code);
void RemoveItem(SaveHero& hero, const std::string& code);  // 0x0018ba30
bool HasAward(const SaveHero& hero, const std::string& code);
// Companions (+0x160): code, a 16-bit count (byte 4) and whether they are in the group (byte 6). Only those in the
// group act in battle (0x00193a98); there are at most 8.
bool HasCompanion(const SaveHero& hero, const std::string& code);       // even if left at home
bool CompanionSelected(const SaveHero& hero, const std::string& code);  // in the group
void AddCompanion(SaveHero& hero, const std::string& code);             // 0x0018d1c0
void RemoveCompanion(SaveHero& hero, const std::string& code);          // 0x0018d498

struct CompanionData {
    std::string code;
    std::string home;  // where they wait when left behind
    int uses = 0;      // 0 = no limit (the case of all the companions of the game)
    int age = 0;
};
std::vector<CompanionData> LoadCompanions(const std::string& directory);

// The hero's companions page (0x001207c8).
enum class CompanionStatus {
    InParty,    // can be dismissed
    Away,       // waits elsewhere: to take them back you have to go to their home
    CanRejoin,  // the hero is at their home
    PartyFull,  // is at their home, but the group is full
};
CompanionStatus StatusOf(const SaveHero& hero, const CompanionData& companion);
// [Read] 0x0010ef90: leaves the group; with a limit of uses, on reaching it they go away for good.
bool DismissCompanion(SaveHero& hero, const CompanionData& companion);
// [Read] 0x00109188: only with the CanRejoin state.
bool RejoinCompanion(SaveHero& hero, const CompanionData& companion);

}  // namespace wargstone
