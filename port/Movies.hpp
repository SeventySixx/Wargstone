// I filmati d'avvio: i `.pss` originali (MPEG-2 e audio PCM), decodificati da `decomp/Mpeg2` e `decomp/PssFile`.
// Senza i file la sequenza è vuota.
#pragma once

#include <SDL3/SDL.h>

#include <filesystem>
#include <memory>
#include <vector>

#include "Mpeg2.hpp"
#include "PssFile.hpp"

namespace wargstone::port {

class Movies {
public:
    Movies() = default;
    Movies(const Movies&) = delete;
    Movies& operator=(const Movies&) = delete;
    ~Movies();

    // `data` è la cartella con `pak/`. [Letto] 0x00207220: Legal, D3P, I2, VCS, VE, in quest'ordine.
    void Start(const std::filesystem::path& data);
    bool active() const { return current_ < movies_.size(); }
    // [Letto] 0x001f3408: il primo (l'avviso legale) non si salta.
    void Skip();
    void Draw(SDL_Renderer* renderer, float width, float height);

private:
    struct Movie {
        std::filesystem::path file;
        bool skippable = true;
    };

    void Open();   // il filmato corrente: decodificatore, audio e orologio
    void Close();  // decodificatore, audio e fotogramma del filmato corrente
    void Advance();

    std::vector<Movie> movies_;
    std::size_t current_ = 0;
    Uint64 started_ = 0;
    int shown_ = 0;  // quanti fotogrammi sono stati decodificati del filmato corrente
    std::unique_ptr<Mpeg2Decoder> decoder_;
    SDL_Texture* frame_ = nullptr;
    SDL_AudioStream* audio_ = nullptr;
};

}  // namespace wargstone::port
