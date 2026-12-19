// Aggiunta del porting: i fondi dei dialoghi ingranditi con Real-ESRGAN (`realesrgan-ncnn-vulkan`). Lo strumento non
// accompagna il gioco: al primo uso, col consenso di chi gioca, si scarica dal rilascio ufficiale. Le immagini si
// generano sul PC di chi gioca, dai suoi dati, e non si distribuiscono.
#pragma once

#include <SDL3/SDL.h>

#include <filesystem>
#include <string>
#include <vector>

namespace wargstone::port {

class Remaster {
public:
    // Confirm: manca lo strumento e si aspetta il consenso a scaricarlo.
    enum class State { Idle, Confirm, Downloading, Extracting, Running, Failed };
    enum class Problem { Tool, Download, Card };  // perché si è in Failed

    Remaster() = default;
    Remaster(const Remaster&) = delete;
    Remaster& operator=(const Remaster&) = delete;
    ~Remaster() { Cancel(); }

    // `tools`: le cartelle dove cercare lo strumento; `download`: dove metterlo se si scarica (vuota: non si scarica);
    // `sources`: i PNG originali; `output`: dove finiscono i nuovi (vuota: non si elabora).
    void Setup(const std::vector<std::filesystem::path>& tools, std::filesystem::path download,
               const std::filesystem::path& sources, std::filesystem::path output);
    bool Ready() const;  // ogni originale ha la sua versione ingrandita
    // Elabora quelli che mancano, un'immagine per processo. Con esito si vede da state().
    void Start();
    void Download();  // il consenso dato in Confirm
    void Poll();
    void Cancel();  // ferma scaricamento ed elaborazione, o chiude la richiesta e l'errore
    State state() const { return state_; }
    Problem problem() const { return problem_; }
    int downloaded() const;  // percentuale dello scaricamento
    int done() const { return done_; }
    int total() const { return total_; }
    // La versione ingrandita di `name` (nome del file originale), o vuota se non c'è.
    std::filesystem::path Find(const std::filesystem::path& name) const;

private:
    bool Next();  // avvia la prossima immagine
    void Upscale();
    // Il programma parte senza finestra di console, anche se il gioco non ne ha una sua.
    bool Spawn(const std::vector<std::string>& args);
    bool Finished(int& code);  // vero quando il programma avviato è uscito
    void Fail(Problem problem);
    void Extract();  // controlla l'archivio scaricato ed estrae i file che servono
    void Install();

    std::filesystem::path tool_, download_, staging_, sources_, output_, partial_;
    Problem problem_ = Problem::Tool;
    std::vector<std::filesystem::path> queue_;
    void* process_ = nullptr;  // HANDLE di Windows
    State state_ = State::Idle;
    int done_ = 0, total_ = 0;
};

}  // namespace wargstone::port
