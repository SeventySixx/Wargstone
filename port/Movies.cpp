#include "Movies.hpp"

#include <cstdio>
#include <exception>
#include <string_view>

namespace wargstone::port {

namespace {

constexpr int kFramesPerSecond = 25;  // [Verificato] sui filmati PAL

}  // namespace

Movies::~Movies() { Close(); }

void Movies::Start(const std::filesystem::path& data) {
    Close();
    movies_.clear();
    current_ = 0;
    std::error_code error;
    for (const char* name : {"Legal", "D3P_Logo", "I2_Logo", "VCS_Logo", "VE_logo"}) {
        const std::filesystem::path file = data / "pak/Assets/Movies/ps2/PAL" / (std::string(name) + ".pss");
        if (std::filesystem::exists(file, error)) movies_.push_back({file, std::string_view(name) != "Legal"});
    }
    if (active()) Open();
}

void Movies::Open() {
    SDL_LogDebug(SDL_LOG_CATEGORY_APPLICATION, "filmato %s", movies_[current_].file.filename().string().c_str());
    started_ = SDL_GetTicks();
    shown_ = 0;
    PssFile pss;
    try {
        pss = LoadPss(movies_[current_].file);
        decoder_ = std::make_unique<Mpeg2Decoder>(std::move(pss.video));
    } catch (const std::exception& error) {
        SDL_Log("filmato %s: %s", movies_[current_].file.filename().string().c_str(), error.what());
        decoder_.reset();
        return;
    }
    if (pss.audio.samples.empty() || !SDL_InitSubSystem(SDL_INIT_AUDIO)) return;
    SDL_AudioSpec spec{};
    spec.format = SDL_AUDIO_S16LE;
    spec.channels = pss.audio.channels;
    spec.freq = pss.audio.rate;
    audio_ = SDL_OpenAudioDeviceStream(SDL_AUDIO_DEVICE_DEFAULT_PLAYBACK, &spec, nullptr, nullptr);
    if (audio_) {
        SDL_PutAudioStreamData(audio_, pss.audio.samples.data(), static_cast<int>(pss.audio.samples.size() * sizeof(std::int16_t)));
        SDL_FlushAudioStream(audio_);
        SDL_ResumeAudioStreamDevice(audio_);
    }
}

void Movies::Close() {
    SDL_DestroyAudioStream(audio_);
    audio_ = nullptr;
    SDL_DestroyTexture(frame_);
    frame_ = nullptr;
    decoder_.reset();
}

void Movies::Advance() {
    Close();
    if (++current_ < movies_.size()) Open();
}

void Movies::Skip() {
    if (!active() || !movies_[current_].skippable) return;
    Advance();
}

void Movies::Draw(SDL_Renderer* renderer, float width, float height) {
    while (active()) {
        if (!decoder_) {  // file illeggibile: si passa al successivo
            Advance();
            continue;
        }
        const int wanted = 1 + static_cast<int>((SDL_GetTicks() - started_) * kFramesPerSecond / 1000);
        // Se il disegno resta indietro si saltano fotogrammi: il tempo è quello dell'orologio.
        bool finished = false;
        while (shown_ < wanted) {
            std::shared_ptr<const YuvFrame> picture;
            try {
                picture = decoder_->Next();
            } catch (const std::exception& error) {
                SDL_Log("filmato: %s", error.what());
            }
            if (!picture) {
                finished = true;
                break;
            }
            ++shown_;
            if (shown_ < wanted) continue;  // non serve disegnare i fotogrammi saltati
            if (!frame_) frame_ = SDL_CreateTexture(renderer, SDL_PIXELFORMAT_IYUV, SDL_TEXTUREACCESS_STREAMING, picture->width, picture->height);
            if (frame_)
                SDL_UpdateYUVTexture(frame_, nullptr, picture->y.data(), picture->width, picture->u.data(), picture->width / 2,
                                     picture->v.data(), picture->width / 2);
        }
        if (finished) {
            Advance();
            continue;
        }
        if (!frame_) return;
        // L'immagine PAL 512x512 riempie lo schermo 4:3.
        const SDL_FRect area{0, 0, width, height};
        SDL_RenderTexture(renderer, frame_, nullptr, &area);
        return;
    }
}

}  // namespace wargstone::port
