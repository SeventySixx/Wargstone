#include "Movies.hpp"

#include <cstdio>

namespace wargstone::port {

namespace {

constexpr int kFramesPerSecond = 25;  // [Verificato] sui filmati PAL

std::filesystem::path Frame(const std::filesystem::path& folder, int number) {
    char name[16];
    std::snprintf(name, sizeof name, "%04d.png", number);
    return folder / name;
}

}  // namespace

Movies::~Movies() { Close(); }

void Movies::Start(const std::filesystem::path& data) {
    Close();
    movies_.clear();
    current_ = 0;
    std::error_code error;
    for (const char* name : {"Legal", "D3P_Logo", "I2_Logo", "VCS_Logo", "VE_logo"}) {
        const std::filesystem::path folder = data / "movies/PAL" / name;
        if (std::filesystem::exists(Frame(folder, 1), error)) movies_.push_back({folder, std::string_view(name) != "Legal"});
    }
    if (active()) Open();
}

void Movies::Open() {
    SDL_LogDebug(SDL_LOG_CATEGORY_APPLICATION, "filmato %s", movies_[current_].folder.filename().string().c_str());
    started_ = SDL_GetTicks();
    shown_ = 0;
    SDL_AudioSpec spec{};
    Uint8* samples = nullptr;
    Uint32 size = 0;
    const std::string sound = (movies_[current_].folder / "sound.wav").string();
    if (!SDL_InitSubSystem(SDL_INIT_AUDIO) || !SDL_LoadWAV(sound.c_str(), &spec, &samples, &size)) return;
    audio_ = SDL_OpenAudioDeviceStream(SDL_AUDIO_DEVICE_DEFAULT_PLAYBACK, &spec, nullptr, nullptr);
    if (audio_) {
        SDL_PutAudioStreamData(audio_, samples, static_cast<int>(size));
        SDL_FlushAudioStream(audio_);
        SDL_ResumeAudioStreamDevice(audio_);
    }
    SDL_free(samples);
}

void Movies::Close() {
    SDL_DestroyAudioStream(audio_);
    audio_ = nullptr;
    SDL_DestroyTexture(frame_);
    frame_ = nullptr;
}

void Movies::Skip() {
    if (!active() || !movies_[current_].skippable) return;
    Close();
    if (++current_ < movies_.size()) Open();
}

void Movies::Draw(SDL_Renderer* renderer, float width, float height) {
    while (active()) {
        const int wanted = 1 + static_cast<int>((SDL_GetTicks() - started_) * kFramesPerSecond / 1000);
        if (wanted != shown_) {
            // Se il disegno resta indietro si saltano fotogrammi: il tempo è quello dell'audio.
            SDL_Surface* picture = SDL_LoadPNG(Frame(movies_[current_].folder, wanted).string().c_str());
            if (!picture) {  // finito
                Close();
                if (++current_ < movies_.size()) Open();
                continue;
            }
            SDL_DestroyTexture(frame_);
            frame_ = SDL_CreateTextureFromSurface(renderer, picture);
            SDL_DestroySurface(picture);
            shown_ = wanted;
        }
        // L'immagine PAL 512x512 riempie lo schermo 4:3.
        const SDL_FRect area{0, 0, width, height};
        SDL_RenderTexture(renderer, frame_, nullptr, &area);
        return;
    }
}

}  // namespace wargstone::port
