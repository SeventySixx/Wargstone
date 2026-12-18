// La Cittadella (cCityMenu, RTTI).
#pragma once

#include <optional>
#include <utility>
#include <vector>

#include "../Citadel.hpp"
#include "cSageMenu.hpp"

namespace wargstone {

// L'animazione di costruzione (`img_citybuildeffect`, 0x00107230): le figure dell'edificio, che ormai si vede sullo sfondo,
// restano sopra ingrandendosi attorno al proprio centro e sfumando. [Letto] 0x00107118: due curve di Bézier quadratiche
// lunghe 0,8 s, ingrandimento 1 -> 2 -> 2,5 e opacità 255 -> 80 -> 0. [Verificato in gioco] fusione normale.
// L'ingrandimento vale sul ritaglio della texture (metà circa della figura a schermo), posto nell'angolo del widget:
// a 1 la copia è piccola e in alto a sinistra, e solo a 2 ha le misure dell'edificio.
struct BuildEffect {
    static constexpr float kSeconds = 0.8f;
    static float Scale(float seconds);  // 1..2,5
    static float Alpha(float seconds);  // 1..0

    struct Rect {
        int x, y, width, height;
    };
    // [Letto] 0x001073e4: dove cade la copia, dall'angolo del widget e dalle misure del ritaglio.
    static Rect Place(int x, int y, int source_width, int source_height, float scale);
};

class cCityMenu : public cSageMenu {
public:
    void Retext(const TextLibrary&) override { Refresh(); }  // porting
    explicit cCityMenu(int hero) : cSageMenu("CityMenu"), hero_(hero) {}
    void OnOpen() override;           // 0x001058f0
    void OnCommand(int id) override;  // 0x001059c0
    void OnFocusMoved() override { Describe(); }
    void OnFocusBack() override;  // [Verificato in gioco] tornando da un'attività la scelta riparte dalla prima
    void ShowGeneralHelp();       // la riga generica al posto di quella del pulsante scelto
    // L'edificio appena eretto, una volta sola: chi disegna ne avvia l'animazione.
    std::optional<Building> TakeBuilt() { return std::exchange(built_, std::nullopt); }
    static const std::vector<const char*>& Pictures(Building building);  // i nomi dei suoi widget

private:
    void Refresh();  // 0x001067d0, 0x00106680, 0x00106db8, 0x00106fb8
    void Describe();  // le righe in alto a destra, secondo il pulsante scelto
    SaveHero& Hero();

    int hero_;
    std::optional<Building> built_;
    std::vector<Building> offered_;  // edificio di ciascun pulsante `butt_build`
};

}  // namespace wargstone
