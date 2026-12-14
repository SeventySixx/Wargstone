// Suoni e musica: registro e scelta della musica di `cMusicManager`, ADPCM della PS2 decodificato qui
// (docs/analysis/audio.md), riproduzione con SDL. Senza dispositivo audio non fa nulla.
#pragma once

#include <SDL3/SDL.h>

#include <array>
#include <cstdint>
#include <filesystem>
#include <future>
#include <map>
#include <string>
#include <vector>

#include "cDice.hpp"
#include "cMusicManager.hpp"

namespace wargstone::port {

class Audio {
public:
    Audio() = default;
    Audio(const Audio&) = delete;
    Audio& operator=(const Audio&) = delete;
    ~Audio();

    // `data` è la cartella con `pak/`. Falso se non si apre l'audio o manca il registro.
    bool Open(const std::filesystem::path& data);
    // Effetto o voce; lo stesso suono non riparte entro 5 ms ([Letto] 0x001f0710).
    void Play(const std::string& tag);
    // Una voce da un file relativo a `pak/`, con il formato degli effetti.
    void PlayFile(const std::string& path);
    // Da chiamare a ogni fotogramma: avvia la musica che la situazione richiede e gestisce dissolvenza e fine brano.
    void Update(const MusicSituation& situation, double seconds);
    // [Letta] 0x0013a8a0: i ritratti dei due interlocutori scelgono il tema del dialogo che si apre.
    void SetConversation(const std::vector<std::string>& portraits);
    // Musica chiesta da una schermata (vittoria, sconfitta).
    void RequestMusic(MusicState state);
    // Livelli 0..5 delle impostazioni.
    void SetVolumes(int music, int effects);

private:
    struct Sound {
        int rate = 44100;
        std::vector<std::int16_t> samples;
        Uint64 last = 0;
    };

    // Il file di un tag, relativo a `pak/`; vuoto se non c'è.
    std::string FileOf(const std::string& tag) const;
    // Legge e decodifica; non tocca l'oggetto, così può girare in un altro thread.
    static Sound Read(const std::filesystem::path& pak, const std::string& path);
    Sound* Load(const std::string& tag);
    // Il brano pronto, o nullptr mentre lo si decodifica in disparte (un brano intero ferma il gioco).
    const Sound* Track(const std::string& tag);
    void Start(const std::string& tag);

    std::filesystem::path pak_;
    cSoundRegistry registry_;
    cMusicManager manager_;
    cDice dice_{1};
    SDL_AudioDeviceID device_ = 0;
    std::array<SDL_AudioStream*, 24> voices_{};  // [Letto] 24 voci per gli effetti
    SDL_AudioStream* music_ = nullptr;
    std::map<std::string, Sound> sounds_;
    std::string next_;   // brano che aspetta la fine della dissolvenza
    std::future<Sound> decoding_;
    std::string decoding_tag_;
    std::string theme_;  // il file del tema di conversazione
    bool playing_ = false;
    float fade_ = 0, music_gain_ = 0.8f, effects_gain_ = 0.8f;
};

}  // namespace wargstone::port
