// Le grafiche «utente» con gli elenchi delle schermate (negozio, inventario, scelta a scorrimento, avversario), e la
// tendina aperta. Posizioni da `tools/menu_screen.py`, che legge le funzioni del gioco.
#pragma once

#include <SDL3/SDL.h>

#include <filesystem>
#include <map>
#include <string>

#include "Graphics.hpp"
#include "menus/cSageMenu.hpp"

namespace wargstone::port {

// Icone degli oggetti (codice -> indice in Items.png).
using ItemIcons = std::map<std::string, int>;
// Codice -> icona (`<Graphics icon>`), per tutti i file di una cartella (oggetti, effetti).
ItemIcons LoadIcons(const std::filesystem::path& folder);
// Il percorso del ritratto di un mostro (`<Portrait file>`).
std::string MonsterPortrait(const std::filesystem::path& assets, const std::string& code);
std::string CompanionPortrait(const std::filesystem::path& assets, const std::string& code);

// Disegna `tag` con i dati della schermata; falso se non è uno degli elenchi.
bool DrawList(Graphics& graphics, const std::string& tag, const SDL_FRect& area, cSageMenu& menu,
              const MenuGame& game, const ItemIcons& icons);

// La barra di scorrimento `sbar_list` della schermata, se è in vista.
void DrawScrollbar(Graphics& graphics, cSageMenu& menu);

// Su e giù nelle schermate a elenco, dove i file non dicono i vicini: fuoco alla riga successiva, con lo scorrimento
// (`vf18` della barra, id 50). Falso se la schermata non è un elenco. [Ipotesi] il comportamento del cursore.
bool MoveInList(cSageMenu& menu, int direction);

// «Altre info»: la descrizione della voce col fuoco in Inventario, Bottega, Taverna o nelle scelte della Cittadella.
// Falso se la schermata non ha voci da descrivere. [Ipotesi] il riquadro è nostro.
bool DrawInfo(Graphics& graphics, cSageMenu& menu, const MenuGame& game);

// La tendina aperta sotto il widget: voci con quella indicata evidenziata. [Ipotesi] l'aspetto è nostro.
void DrawDropList(Graphics& graphics, const cMenu& layout, const Widget& widget, int chosen);

}  // namespace wargstone::port
