// Gli effetti delle funzioni QUEST_* sul salvataggio che riguardano mappa, rovine, incontri e possessi. Nomi nostri.
#pragma once

#include <map>
#include <string>
#include <vector>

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
// Compagni (+0x160): codice, un conteggio a 16 bit (byte 4) e se è nel gruppo (byte 6). Solo quelli nel gruppo
// agiscono in battaglia (0x00193a98); al massimo sono 8.
bool HasCompanion(const SaveHero& hero, const std::string& code);       // anche se lasciato a casa sua
bool CompanionSelected(const SaveHero& hero, const std::string& code);  // nel gruppo
void AddCompanion(SaveHero& hero, const std::string& code);             // 0x0018d1c0
void RemoveCompanion(SaveHero& hero, const std::string& code);          // 0x0018d498

struct CompanionData {
    std::string code;
    std::string home;  // dove aspetta quando è lasciato
    int uses = 0;      // 0 = senza limite (è il caso di tutti i compagni del gioco)
    int age = 0;
};
std::vector<CompanionData> LoadCompanions(const std::string& directory);

// La scheda dei compagni dell'eroe (0x001207c8).
enum class CompanionStatus {
    InParty,    // si può congedare
    Away,       // aspetta altrove: per riprenderlo bisogna andare a casa sua
    CanRejoin,  // l'eroe è a casa sua
    PartyFull,  // è a casa sua, ma il gruppo è al completo
};
CompanionStatus StatusOf(const SaveHero& hero, const CompanionData& companion);
// [Letta] 0x0010ef90: lascia il gruppo; con un limite di usi, al raggiungerlo se ne va per sempre.
bool DismissCompanion(SaveHero& hero, const CompanionData& companion);
// [Letta] 0x00109188: solo con lo stato CanRejoin.
bool RejoinCompanion(SaveHero& hero, const CompanionData& companion);

}  // namespace wargstone
