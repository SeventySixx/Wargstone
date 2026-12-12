// La Cittadella: i nove edifici, il loro prezzo e cosa danno. Nomi nostri (nel gioco: tabella a 0x002c01b0 e
// cCityMenu). Evidenze: docs/analysis/citadel.md
#pragma once

#include <array>
#include <string>
#include <vector>

#include "HeroSave.hpp"

namespace wargstone {

// Indice nel gioco e in `SaveHero::buildings` (+0x190).
enum class Building {
    Dungeon,        // cattura dei nemici e cavalcature
    MageTower,      // studio degli incantesimi dai prigionieri
    Stable,         // addestramento delle cavalcature
    Forge,          // creazione di oggetti
    SiegeWorkshop,  // assedio delle città
    Temple,         // abilità in cambio di oro
    Towers,         // dimezza le ribellioni
    Vault,          // rendita delle città +50%
    Statues         // titolo di re o regina, morale +5
};

constexpr int kBuildings = 9;

struct BuildingInfo {
    int cost;
    int requires_building;  // -1: nessuno
    const char* name;       // chiave della libreria dei testi
    const char* help;
};

// [Letta] tabella a 0x002c01b0.
const BuildingInfo& Info(Building building);
bool IsBuilt(const SaveHero& hero, Building building);
// [Letta] 0x001067d0: gli edifici non costruiti, nell'ordine dei pulsanti.
std::vector<Building> Unbuilt(const SaveHero& hero);
// [Letta] 0x001067d0: non costruito, edificio richiesto presente, oro sufficiente.
bool CanBuild(const SaveHero& hero, Building building);

struct BuildResult {
    bool built = false;
    // Statue: premio da aggiungere (il suo script dà il morale) e formato del nuovo nome dell'eroe.
    std::string award, title_text;
};

// [Letta] 0x001059c0. `female`: dal ritratto dell'eroe.
BuildResult Build(SaveHero& hero, Building building, bool female);

// [Letta] 0x001059c0: oltre questo numero di oggetti creati la forgia non ne fa altri.
constexpr int kForgedItemLimit = 250;

}  // namespace wargstone
