// La mappa del mondo: piastrelle, strade, luoghi, figure animate, segnali di missione, particelle, cursore e
// scorrimento. Lo stato della campagna arriva da `Campaign`; le regole sono in docs/analysis/ui.md.
#pragma once

#include <filesystem>
#include <functional>
#include <map>
#include <random>
#include <set>
#include <string>
#include <vector>

#include "Graphics.hpp"
#include "WorldMap.hpp"
#include "cParticleSystem.hpp"
#include "cSprite.hpp"
#include "menus/cSageMenu.hpp"

namespace wargstone::port {

// I segnali delle città, con i numeri di 0x001d9550.
enum class MapMarker { None, Main, Side, Again, Locked, Rumor };

// Ciò che cambia con le missioni: lo calcola la campagna, non a ogni fotogramma.
struct MapMarks {
    std::map<std::string, MapMarker> cities;
    std::set<std::string> targets;  // luoghi con un passo di missione da compiere
};

class MapView {
public:
    explicit MapView(const std::filesystem::path& data);

    // Aggiunta del porting: in 16:9 si vede più mappa ai due lati, con lo stesso centro.
    void SetWide(bool wide);
    // Aggiunta del porting («Percorso migliorato»): il percorso indicato è una scia di globi e scintille che scorre
    // dall'eroe alla meta, al posto della riga spessa.
    void SetGlowPath(bool glow) { glow_path_ = glow; }
    float Width() const { return 1024 + extra_; }
    // Vero se il cursore o l'eroe cadono sotto il riquadro `area` dello schermo (in 16:9 si fa trasparente).
    bool Under(const SDL_FRect& area) const;

    // La mappa si apre (o l'eroe è spostato): telecamera e cursore sul luogo.
    void Open(const WorldMap& map, const std::string& place);
    // Fa scorrere animazioni e particelle; `x`, `y` sono la spinta di croce e leva (6 = la croce).
    void Advance(double seconds, const SaveHero& hero, const WorldMap& map, const MapMarks& marks);
    void Steer(double seconds, float x, float y, const SaveHero& hero, const WorldMap& map);
    // In viaggio la telecamera segue l'eroe ([Ipotesi]).
    // Dove cade sullo schermo un punto della mappa.
    SDL_FPoint Screen(float x, float y) const { return {x - camera_x_, y - camera_y_}; }
    void Follow(float x, float y);
    float Extra() const { return extra_; }  // la larghezza in più in 16:9

    // I suoni degli effetti partiti (`snd_...`), da suonare.
    std::vector<std::string> TakeSounds() { return std::exchange(sounds_, {}); }
    // Particella su un luogo, con un'eventuale scritta che sale ([Letto] 0x0018de18, 0x0016bc20).
    void Notify(const std::string& effect, const std::string& place, std::string text = {},
                std::string font = {}) {
        notices_.push_back({effect, place, std::move(text), std::move(font)});
    }

    // Il luogo sotto il cursore, o vuoto.
    std::string Hovered(const SaveHero& hero, const WorldMap& map) const;

    struct Walker {
        float x = 0, y = 0, angle = 3.14159265f;  // rivolto a sud da fermo
    };
    // `route`: il percorso da mettere in evidenza, coi luoghi in ordine; `travelling`: l'eroe è in viaggio; `ahead`:
    // non ha ancora raggiunto il primo luogo del percorso.
    void Draw(Graphics& graphics, const SaveHero& hero, const WorldMap& map, const MapMarks& marks,
              const Walker& walker, const std::vector<std::string>& route, bool travelling,
              bool ahead, const std::string& hovered, const std::function<std::string(const std::string&)>& name);
    void DrawCursor(Graphics& graphics) const;
    // Le frecce della missione scelta, attorno al luogo (x, y) dell'eroe.
    void DrawArrows(Graphics& graphics, float x, float y, const std::vector<float>& angles) const;
    // La figurina del luogo indicato, per la scheda in alto a destra.
    void DrawPicture(Graphics& graphics, const std::string& code, float x, float y) const;

private:
    struct CityLook {
        int state = 2;  // 1 troppo alta, 2 libera, 3 presa, 4 in rivolta
        bool castle = false;  // con la cittadella: il castello grande
    };
    CityLook Look(const SaveHero& hero, const WorldMap& map, const std::string& code) const;
    SDL_FRect Area(const SaveHero& hero, const WorldMap& map, const std::string& code) const;
    void Figure(Graphics& graphics, const std::string& id, SpriteAnimationType type, float x, float y, float angle);
    std::string MonsterSprite(const std::string& monster);
    void ClampCamera();
    void DrawGlowPath(Graphics& graphics, const std::vector<SDL_FPoint>& points) const;
    void Announce(const SaveHero& hero, const WorldMap& map, int now);

    std::filesystem::path assets_;
    std::map<std::string, cSpriteData> sprites_;
    std::map<std::string, int> city_types_, ruin_icons_, waypoint_types_, pictures_;
    std::map<std::string, std::vector<std::string>> hero_sprites_;  // professione -> figura di ogni ritratto
    std::map<std::string, std::string> encounter_sprites_, monster_sprites_;
    std::map<std::string, std::pair<std::string, std::string>> encounter_roads_;
    std::mt19937 random_{7};
    cParticleSystem particles_;
    struct Notice {
        std::string effect, place, text, font;
        float x = 0, y = 0;
        int start = 0;
    };
    std::vector<Notice> notices_, rising_;  // in attesa e visibili
    int now_ = 0;
    std::map<std::string, int> emitters_;  // chiave (luogo e posto) -> emettitore acceso
    // Mostri e rovine già visti, per accorgersi di chi compare o sparisce.
    std::u16string announced_hero_;
    std::set<std::string> announced_monsters_, announced_ruins_;
    std::vector<std::string> sounds_;
    double time_ = 0;
    bool glow_path_ = false;
    float extra_ = 0;  // quanto la vista è più larga di 1024
    float camera_x_ = 0, camera_y_ = 0;  // punto della mappa nell'angolo dello schermo
    float cursor_x_ = 0, cursor_y_ = 0;  // punto della mappa
    float hero_x_ = 0, hero_y_ = 0;      // dove è stato disegnato l'eroe, sulla mappa
};

}  // namespace wargstone::port
