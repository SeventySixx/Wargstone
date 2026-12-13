// I filmati d'avvio: fotogrammi PNG a 25 al secondo e audio WAV preparati da `tools/movies.py --frames`
// (il gioco legge i `.pss`; qui non c'è un decodificatore MPEG-2). Senza i file la sequenza è vuota.
#pragma once

#include <SDL3/SDL.h>

#include <filesystem>
#include <vector>

namespace wargstone::port {

class Movies {
public:
    Movies() = default;
    Movies(const Movies&) = delete;
    Movies& operator=(const Movies&) = delete;
    ~Movies();

    // `data` è la cartella con `movies/`. [Letto] 0x00207220: Legal, D3P, I2, VCS, VE, in quest'ordine.
    void Start(const std::filesystem::path& data);
    bool active() const { return current_ < movies_.size(); }
    // [Letto] 0x001f3408: il primo (l'avviso legale) non si salta.
    void Skip();
    void Draw(SDL_Renderer* renderer, float width, float height);

private:
    struct Movie {
        std::filesystem::path folder;
        bool skippable = true;
    };

    void Open();   // il filmato corrente: audio e orologio
    void Close();  // audio e fotogramma del filmato corrente

    std::vector<Movie> movies_;
    std::size_t current_ = 0;
    Uint64 started_ = 0;
    int shown_ = 0;  // il fotogramma in `frame_`
    SDL_Texture* frame_ = nullptr;
    SDL_AudioStream* audio_ = nullptr;
};

}  // namespace wargstone::port
