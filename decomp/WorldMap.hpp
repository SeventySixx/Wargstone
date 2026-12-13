// La mappa del mondo e il viaggio: luoghi, strade, percorso, giorni, rendite e incontri. Nomi nostri.
// Evidenze: docs/analysis/map.md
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
    bool visible = false;  // senza una voce nel salvataggio
    int level = 0;         // città: livello minimo dell'eroe per andarci
    int income = 0;        // città: rendita mensile se conquistata
    std::vector<std::string> items, spells;  // città: quelli dei suoi difensori
};

struct WorldMap {
    std::map<std::string, MapPlace> places;
    std::vector<std::pair<std::string, std::string>> roads;
};
// `assets` è la cartella "analysis/pak/Assets".
WorldMap LoadWorldMap(const std::string& assets);

// [Letta] 0x001703b8: vale la voce del salvataggio (byte 7), altrimenti il file; una rovina aperta o conclusa si vede.
bool PlaceVisible(const SaveHero& hero, const WorldMap& map, const std::string& code);
// [Letta] 0x00174048: A* fra luoghi visibili, con la distanza in linea retta come costo. Torna i luoghi da attraversare,
// destinazione compresa; vuoto se non ci si arriva.
std::vector<std::string> FindPath(const SaveHero& hero, const WorldMap& map, const std::string& from,
                                  const std::string& to);
// [Letta] 0x001dac38: giorni di una strada, uno ogni 40 punti di lunghezza e almeno uno.
int RoadDays(const WorldMap& map, const std::string& a, const std::string& b);
// [Letta] 0x0016b7e0: con una cavalcatura i giorni diventano `giorni + 1 - velocità`, almeno uno.
int TravelDays(int road_days, bool mounted, int mount_speed);
// [Letta] 0x0018de18: avanza la data; al cambio di mese le città conquistate accumulano la rendita (+50% con l'edificio
// 7) e ognuna può ribellarsi (0,5%, la metà con l'edificio 6). Torna la città ribellata, se c'è.
std::string AdvanceDays(SaveHero& hero, const WorldMap& map, int days, cDice& dice);

// L'assedio: una battaglia (tipo 6) contro i difensori della città.
// [Letta] 0x00172e28: una città in rivolta si può sempre riconquistare; una mai presa richiede l'edificio 4 della
// cittadella. Le città chiuse (stato 3 e 4) non si assediano.
bool CanSiege(const SaveHero& hero, const WorldMap& map, const std::string& city);
// [Letta] 0x00166268: il mostro MCIT al suo livello di base, con oggetti e incantesimi della città. [Verificata] in gioco.
std::optional<Combatant> CityDefenders(BattleSetup& setup, const WorldMap& map, const std::string& city);
// [Letta] 0x00165bc8 e 0x0018c1c0: la voce della città registra l'esito; lo stato torna 0 e la rendita si azzera.
void ResolveSiege(SaveHero& hero, const std::string& city, bool won);

// Un viaggio verso un luogo, una tratta alla volta. `host` fornisce eroe, script degli incontri e dadi.
class Journey {
public:
    enum class Event {
        Encounter,  // a metà tratta: combattere, poi Resolve
        Reached,    // arrivo a un luogo (il chiamante avvisa le missioni: OnEnterLocation)
        Done,
    };
    struct Step {
        Event event = Event::Done;
        std::string place;      // Reached
        std::string encounter;  // Encounter
        int days = 0;           // Reached
        int income = 0;         // Reached: oro raccolto in città
        std::string revolt;     // Reached: città ribellata, che interrompe il viaggio
        std::vector<std::string> accrued;  // Reached: città dove col mese nuovo è maturata una rendita
    };

    // [Letta] 0x00135690: falso se non c'è percorso o la città chiede un livello più alto.
    Journey(QuestHost& host, const WorldMap& map, const std::string& destination, int mount_speed);
    bool valid() const { return !path_.empty(); }
    const std::vector<std::string>& path() const { return path_; }

    Step Next();
    // Esito dell'incontro: lo script (OnComplete) fa proseguire o tornare indietro. Chi torna non spende giorni.
    void Resolve(bool won);
    // [Letta] 0x00163188: dopo una tratta, al più un incontro compare o sparisce.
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
