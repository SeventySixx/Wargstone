// «Giocatore singolo»: scelta dell'eroe e di cosa fare (cSinglePlayerMenu, RTTI).
#pragma once

#include "cSageMenu.hpp"

namespace wargstone {

// [Letta] cCityMenu e 0x001513d8: la Cittadella si apre fuori dalle città o in una città conquistata.
bool CanEnterCitadel(const SaveHero& hero);

class cSinglePlayerMenu : public cSageMenu {
public:
    void Retext(const TextLibrary& before) override;  // porting
    cSinglePlayerMenu() : cSageMenu("SinglePlayerMenu") {}

    // [Letta] 0x00150c60: apre la schermata; senza eroi apre anche la creazione.
    static void OpenOn(cMenuStack& stack);

    void OnOpen() override;                       // 0x00150ef0
    void OnCommand(int id) override;              // 0x001513d8
    void OnSelect(int id, int index) override;    // 0x00151f00
    void OnFocusBack() override;

    int Hero() const { return hero_; }

private:
    void Select(int hero);  // 0x00152238

    int hero_ = -1;
};

}  // namespace wargstone
