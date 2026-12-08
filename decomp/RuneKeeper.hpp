// La conquista delle rune: una battaglia contro il Custode della runa. Nomi nostri.
// Evidenze: docs/analysis/runes.md
#pragma once

#include <optional>
#include <string>
#include <vector>

#include "BattleSetup.hpp"
#include "HeroSave.hpp"

namespace wargstone {

struct RuneSite {
    std::string rune;
    std::string guard;     // codice del mostro custode
    std::string location;  // luogo della mappa
    int level = 0;
};
// Le rune custodite di Assets/Runes/Runes.xml: basi, poi modifiche, poi potenze, come le tiene il gioco.
std::vector<RuneSite> LoadRuneSites(const std::string& path);

// [Letta] 0x00172e28: la voce «Cerca le Rune» compare se il luogo custodisce una runa, l'eroe ha la Forgia
// (edificio 3 della cittadella) e non ha ancora quella runa. Il livello dell'eroe non conta.
const RuneSite* RuneToSeek(const SaveHero& hero, const std::vector<RuneSite>& sites, const std::string& location);

// [Letta] 0x00166268, battaglia di tipo 8: il mostro custode al livello della runa (anche oltre il suo massimo), con
// il Tomo (IRKT) e la Chiave del Custode (IRKK) al posto dei suoi oggetti in quelle posizioni.
std::optional<Combatant> RuneKeeper(BattleSetup& setup, const RuneSite& site);

// [Letta] 0x00165bc8: a battaglia vinta la runa entra fra quelle dell'eroe, se non c'è già. Torna vero se è nuova.
bool WinRune(SaveHero& hero, const std::string& rune);

}  // namespace wargstone
