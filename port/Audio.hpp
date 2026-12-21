// Sounds and music: registry and music choice of `cMusicManager`, PS2 ADPCM decoded here (docs/public/TECHNICAL_NOTES.md),
// playback with SDL. Without an audio device it does nothing.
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

    // `data` is the folder with `pak/`. False if audio does not open or the registry is missing.
    bool Open(const std::filesystem::path& data);
    // Effect or voice; the same sound does not restart within 5 ms ([Read] 0x001f0710).
    void Play(const std::string& tag);
    // A voice from a file relative to `pak/`, with the format of the effects. It has a stream of its own: it takes
    // the place of the one playing, and an empty path only stops it (a skipped scene).
    void PlayFile(const std::string& path);
    // To be called every frame: starts the music the situation requires and handles fade and end of track.
    void Update(const MusicSituation& situation, double seconds);
    // [Read] 0x0013a8a0: the portraits of the two speakers choose the theme of the dialogue that opens.
    void SetConversation(const std::vector<std::string>& portraits);
    // Music requested by a screen (victory, defeat).
    void RequestMusic(MusicState state);
    // Levels 0..5 of the settings. `voices` (port) rules the scenes and the `snd_voice_` sounds.
    // `narrating`: [Read] 0x001e0930: a third of the music under the voice of a story scene.
    void SetVolumes(int music, int effects, int voices, bool narrating = false);

private:
    struct Sound {
        int rate = 44100;
        std::vector<std::int16_t> samples;
        Uint64 last = 0;
    };

    // The file of a tag, relative to `pak/`; empty if there is none.
    std::string FileOf(const std::string& tag) const;
    // Reads and decodes; does not touch the object, so it can run in another thread.
    static Sound Read(const std::filesystem::path& pak, const std::string& path);
    Sound* Load(const std::string& tag);
    // The track when ready, or nullptr while it is being decoded on the side (a whole track would stall the game).
    const Sound* Track(const std::string& tag);
    void Start(const std::string& tag);

    std::filesystem::path pak_;
    cSoundRegistry registry_;
    cMusicManager manager_;
    cDice dice_{1};
    SDL_AudioDeviceID device_ = 0;
    std::array<SDL_AudioStream*, 24> voices_{};  // [Read] 24 voices for the effects
    SDL_AudioStream* music_ = nullptr;
    SDL_AudioStream* narration_ = nullptr;
    std::map<std::string, Sound> sounds_;
    std::string next_;   // track waiting for the end of the fade
    std::future<Sound> decoding_;
    std::string decoding_tag_;
    std::string theme_;  // the file of the conversation theme
    bool playing_ = false;
    float fade_ = 0, music_gain_ = 0.8f, effects_gain_ = 0.8f, voice_gain_ = 0.8f;
};

}  // namespace wargstone::port
