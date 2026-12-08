// Il menu di un luogo della mappa e le voci della Taverna. Nomi nostri; le etichette sono quelle del gioco.
// Evidenze: docs/analysis/map.md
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
    std::string city;  // vuota: ovunque
    bool sticky = false;
    int cost = 0;
    Condition condition = Condition::None;
    std::string data;  // voce, missione, oggetto o numero richiesto
};
// Assets/Rumors/*.xml, in ordine di codice.
std::vector<Rumor> LoadRumors(const std::string& directory);

// [Letta] 0x0017d9f8: le voci non ancora sentite di quel luogo, con la condizione soddisfatta; in città solo se non è
// in rivolta e l'eroe ne ha il livello.
std::vector<const Rumor*> RumorsAt(const SaveHero& hero, const std::vector<Rumor>& rumors, const WorldMap& map,
                                   const std::string& place);
// [Letta] 0x001586e8 e 0x0018cd70: si paga e la voce entra in testa all'elenco, dopo quelle fisse (al più tre) se non è
// fissa. Falso se l'oro non basta o è già nota.
bool HearRumor(SaveHero& hero, const Rumor& rumor);

enum class PlaceAction {
    Citadel,    // [YOURCASTLE]
    Siege,      // [SIEGE]
    GetQuests,  // [GETQUESTS]
    Tavern,     // [TAVERN]
    Shop,       // [SHOP]
    Inventory,  // [HEROINVENTORY]
    QuestStep,  // l'azione di una missione in corso (OnQueryAction)
    SeekRune,   // [SEARCHFORRUNES]
};
// [Letta] 0x00172e28: le voci del menu nell'ordine del gioco, senza «Annulla». `quest_step` dice se una missione in
// corso ha qualcosa da fare qui.
std::vector<PlaceAction> PlaceActions(const SaveHero& hero, const WorldMap& map, const std::vector<Rumor>& rumors,
                                      const std::vector<RuneSite>& runes, const std::string& place, bool quest_step);

}  // namespace wargstone
