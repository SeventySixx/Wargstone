// Aggiunta del porting: prepara i dati del gioco dall'immagine del disco di chi gioca (.chd o .iso), senza programmi
// esterni. Il risultato ha la stessa disposizione di `analysis/`: `pak/`, `png/`, `lua_src/`.
#pragma once

#include <atomic>
#include <filesystem>
#include <functional>
#include <string>

namespace wargstone::port {

struct InstallProgress {
    std::function<void(std::string)> log;  // una riga per volta, nella lingua scelta
    std::atomic<float> fraction{0};        // da 0 a 1
    std::atomic<bool> cancel{false};
};

// Vero se in `folder` ci sono i dati (messi lì da InstallGame, che li fa comparire solo a lavoro finito).
bool HasGameData(const std::filesystem::path& folder);

// Estrae in `destination` passando da `destination`.partial. In caso di errore lo dice nel log e non lascia nulla.
bool InstallGame(const std::filesystem::path& image, const std::filesystem::path& destination, InstallProgress& progress);

}  // namespace wargstone::port
