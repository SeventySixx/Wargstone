// Aggiunta del porting: la finestra del primo avvio, quando i dati del gioco non ci sono ancora. La grafica è nostra
// (quella del gioco sta nel disco, che ancora non è stato letto): solo il logo e forme disegnate qui.
#pragma once

#include <SDL3/SDL.h>

#include <filesystem>
#include <string>

namespace wargstone::port {

struct SetupOptions {
    std::filesystem::path destination, logo;
    std::filesystem::path image;  // prove: installa subito questo file
    std::string shot;             // prove: salva la schermata qui ed esce
};

// Vero se i dati sono installati e si è premuto «Gioca»; falso se la finestra è stata chiusa.
bool RunSetup(SDL_Window* window, SDL_Renderer* renderer, const SetupOptions& options);

}  // namespace wargstone::port
