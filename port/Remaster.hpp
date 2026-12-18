// Aggiunta del porting: i fondi dei dialoghi ingranditi con Real-ESRGAN (`realesrgan-ncnn-vulkan`, che accompagna il
// gioco nella cartella `upscaler/`). Le immagini si generano sul PC di chi gioca, dai suoi dati, e non si distribuiscono.
#pragma once

#include <SDL3/SDL.h>

#include <filesystem>
#include <vector>

namespace wargstone::port {

class Remaster {
public:
    enum class State { Idle, Running, Failed };

    Remaster() = default;
    Remaster(const Remaster&) = delete;
    Remaster& operator=(const Remaster&) = delete;
    ~Remaster() { Cancel(); }

    // `tools`: le cartelle dove cercare lo strumento; `sources`: i PNG originali; `output`: dove finiscono i nuovi
    // (vuota: non si elabora).
    void Setup(const std::vector<std::filesystem::path>& tools, const std::filesystem::path& sources,
               std::filesystem::path output);
    bool Ready() const;  // ogni originale ha la sua versione ingrandita
    // Elabora quelli che mancano, un'immagine per processo. Con esito si vede da state().
    void Start();
    void Poll();
    void Cancel();  // ferma l'elaborazione o chiude l'errore
    State state() const { return state_; }
    bool missing_tool() const { return tool_.empty(); }
    int done() const { return done_; }
    int total() const { return total_; }
    // La versione ingrandita di `name` (nome del file originale), o vuota se non c'è.
    std::filesystem::path Find(const std::filesystem::path& name) const;

private:
    bool Next();  // avvia la prossima immagine

    std::filesystem::path tool_, sources_, output_, partial_;
    std::vector<std::filesystem::path> queue_;
    SDL_Process* process_ = nullptr;
    State state_ = State::Idle;
    int done_ = 0, total_ = 0;
};

}  // namespace wargstone::port
