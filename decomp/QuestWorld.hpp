// Gli effetti delle funzioni QUEST_* sul salvataggio che riguardano mappa, rovine, incontri e possessi. Nomi nostri.
#pragma once

#include <map>
#include <string>

#include "HeroSave.hpp"

namespace wargstone {

struct Encounter {
    std::string start, end;  // i due luoghi della strada (Assets/Encounters, elemento Location)
};
using EncounterTable = std::map<std::string, Encounter>;
// Legge tutti gli .xml della cartella.
EncounterTable LoadEncounters(const std::string& directory);

// Luoghi (+0x110, 12 byte): codice, due byte, stato della città (byte 6), visibile (byte 7).
void SetVisible(SaveHero& hero, const std::string& place, bool visible);  // 0x00171b00
bool IsVisible(const SaveHero& hero, const std::string& place);           // 0x00171ef8
void SetCityStatus(SaveHero& hero, const std::string& city, int status);  // 0x001ccd98

// Rovine aperte (+0x1f4) e concluse (+0x204, al massimo 3): codice, numero, volte da fare, -1, concluse.
void AddRuin(SaveHero& hero, const std::string& code);     // 0x00172038
void FinishRuin(SaveHero& hero, const std::string& code);  // 0x00172390
int RuinCount(const SaveHero& hero, const std::string& code);

// Incontri sulle strade (+0x214).
void AddEncounter(SaveHero& hero, const std::string& code);  // 0x001726e8
// [Letta] 0x00172bf8: il primo incontro attivo sulla strada fra i due luoghi, in un senso o nell'altro; vuoto se manca.
std::string EncounterAt(const SaveHero& hero, const EncounterTable& table, const std::string& a, const std::string& b);
void RemoveEncounter(SaveHero& hero, const std::string& code);

bool HasItem(const SaveHero& hero, const std::string& code);
void RemoveItem(SaveHero& hero, const std::string& code);  // 0x0018ba30
bool HasAward(const SaveHero& hero, const std::string& code);
bool HasCompanion(const SaveHero& hero, const std::string& code);       // nel gruppo, anche non attivo
bool CompanionSelected(const SaveHero& hero, const std::string& code);  // attivo (byte 6 della voce)
void AddCompanion(SaveHero& hero, const std::string& code);             // 0x0018d1c0
void RemoveCompanion(SaveHero& hero, const std::string& code);          // 0x0018d498

}  // namespace wargstone
