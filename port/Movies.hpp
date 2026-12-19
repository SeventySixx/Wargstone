// The startup movies: the original `.pss` (MPEG-2 and PCM audio), decoded by `decomp/Mpeg2` and `decomp/PssFile`.
// Without the files the sequence is empty.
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

    // `data` is the folder with `pak/`. [Read] 0x00207220: Legal, D3P, I2, VCS, VE, in this order.
    void Start(const std::filesystem::path& data);
    bool active() const { return current_ < movies_.size(); }
    // [Read] 0x001f3408: the first (the legal notice) cannot be skipped.
    void Skip();
    void Draw(SDL_Renderer* renderer, float width, float height);

private:
    struct Movie {
        std::filesystem::path file;
        bool skippable = true;
    };

    void Open();   // the current movie: decoder, audio and clock
    void Close();  // decoder, audio and frame of the current movie
    void Advance();

    std::vector<Movie> movies_;
    std::size_t current_ = 0;
    Uint64 started_ = 0;
    int shown_ = 0;  // how many frames of the current movie have been decoded
    std::unique_ptr<Mpeg2Decoder> decoder_;
    SDL_Texture* frame_ = nullptr;
    SDL_AudioStream* audio_ = nullptr;
};

}  // namespace wargstone::port
