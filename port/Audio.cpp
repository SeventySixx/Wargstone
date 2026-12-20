#include "Audio.hpp"
#include "Language.hpp"

#include <algorithm>
#include <chrono>
#include <fstream>
#include <iterator>

#include "BinaryXml.hpp"
#include "cOptionsManager.hpp"

namespace wargstone::port {

namespace {

constexpr int kMusicRate = 44100;
constexpr float kFadeSeconds = 2;  // [Read] Assets.xml: fade="2" for the music

// PS2 ADPCM: 16-byte blocks, 28 samples (like `decode` of tools/audio.py, verified with ffmpeg).
std::vector<std::int16_t> Decode(const std::uint8_t* blocks, std::size_t size) {
    static constexpr int kFilters[5][2] = {{0, 0}, {60, 0}, {115, -52}, {98, -55}, {122, -60}};
    std::vector<std::int16_t> samples;
    samples.reserve(size / 16 * 28);
    int previous = 0, before = 0;
    for (std::size_t at = 0; at + 16 <= size; at += 16) {
        if (blocks[at + 1] == 7) continue;
        const int shift = blocks[at] & 0x0f, filter = std::min(blocks[at] >> 4, 4);
        for (int i = 2; i < 16; ++i) {
            for (const int nibble : {blocks[at + i] & 0x0f, blocks[at + i] >> 4}) {
                int value = ((nibble << 12) - ((nibble & 8) << 13)) >> shift;
                value += (previous * kFilters[filter][0] + before * kFilters[filter][1]) / 64;
                value = std::clamp(value, -32768, 32767);
                samples.push_back(static_cast<std::int16_t>(value));
                before = previous;
                previous = value;
            }
        }
    }
    return samples;
}

SDL_AudioStream* NewStream(SDL_AudioDeviceID device, int rate) {
    const SDL_AudioSpec spec{SDL_AUDIO_S16, 1, rate};
    SDL_AudioStream* stream = SDL_CreateAudioStream(&spec, nullptr);
    if (stream && !SDL_BindAudioStream(device, stream)) {
        SDL_DestroyAudioStream(stream);
        return nullptr;
    }
    return stream;
}

bool Idle(SDL_AudioStream* stream) {
    return SDL_GetAudioStreamQueued(stream) <= 0 && SDL_GetAudioStreamAvailable(stream) <= 0;
}

}  // namespace

Audio::~Audio() {
    for (SDL_AudioStream* voice : voices_) SDL_DestroyAudioStream(voice);
    SDL_DestroyAudioStream(music_);
    SDL_DestroyAudioStream(narration_);
    if (device_) SDL_CloseAudioDevice(device_);
}

bool Audio::Open(const std::filesystem::path& data) {
    pak_ = data / "pak";
    const auto assets = LoadBinaryXml((pak_ / "Assets/ps2/Assets.xml").string());
    if (!assets || !registry_.Load(*assets)) return false;
    const auto themes = LoadBinaryXml((pak_ / "Assets/Music/StandardThemes.xml").string());
    if (!themes || !manager_.LoadThemes(*themes)) SDL_Log("dialogue themes not read");
    if (!SDL_InitSubSystem(SDL_INIT_AUDIO)) return false;
    device_ = SDL_OpenAudioDevice(SDL_AUDIO_DEVICE_DEFAULT_PLAYBACK, nullptr);
    if (!device_) return false;
    for (SDL_AudioStream*& voice : voices_) voice = NewStream(device_, 22050);
    music_ = NewStream(device_, kMusicRate);
    narration_ = NewStream(device_, 22050);
    return true;
}

std::string Audio::FileOf(const std::string& tag) const {
    const SoundEntry* entry = registry_.Find(tag);
    // Without an entry in the registry, a file path (the voices of the scenes).
    if (!entry && tag.find('/') == std::string::npos) return {};
    std::string path = entry ? entry->file : tag;
    std::replace(path.begin(), path.end(), '\\', '/');
    return path;
}

Audio::Sound Audio::Read(const std::filesystem::path& pak, const std::string& path) {
    Sound sound;
    if (path.empty()) return sound;
    std::string file = path;
    if (file.starts_with("English/")) {
        const std::string local = LanguageFolder() + file.substr(7);
        if (std::filesystem::exists(pak / local)) file = local;
    }
    std::ifstream in(pak / file, std::ios::binary);
    const std::vector<std::uint8_t> bytes{std::istreambuf_iterator<char>(in), std::istreambuf_iterator<char>()};
    // [Read] 0x001f0128: the effects have frequency, 16/28 and number of blocks; the music (`.ogg`) only the blocks.
    if (path.ends_with(".ogg")) {
        sound.rate = kMusicRate;
        sound.samples = Decode(bytes.data(), bytes.size());
    } else if (bytes.size() > 12) {
        sound.rate = static_cast<int>(bytes[0] | bytes[1] << 8 | bytes[2] << 16 | bytes[3] << 24);
        sound.samples = Decode(bytes.data() + 12, bytes.size() - 12);
    }
    if (sound.samples.empty()) SDL_Log("sound not read: %s", path.c_str());
    return sound;
}

Audio::Sound* Audio::Load(const std::string& tag) {
    const auto found = sounds_.find(tag);
    if (found != sounds_.end()) return &found->second;
    return &sounds_.emplace(tag, Read(pak_, FileOf(tag))).first->second;
}

const Audio::Sound* Audio::Track(const std::string& tag) {
    if (decoding_.valid() && decoding_.wait_for(std::chrono::seconds(0)) == std::future_status::ready) {
        sounds_.emplace(decoding_tag_, decoding_.get());
    }
    const auto found = sounds_.find(tag);
    if (found != sounds_.end()) return &found->second;
    // One at a time: if the previous one is playing, the new one starts when it has finished.
    if (!decoding_.valid()) {
        decoding_tag_ = tag;
        decoding_ = std::async(std::launch::async, Read, pak_, FileOf(tag));
    }
    return nullptr;
}

void Audio::Play(const std::string& tag) {
    const float gain = tag.starts_with("snd_voice_") ? voice_gain_ : effects_gain_;
    if (!device_ || gain <= 0) return;
    Sound* sound = Load(tag);
    const Uint64 now = SDL_GetTicks();
    if (sound->samples.empty() || (sound->last && now - sound->last < 5)) return;
    for (SDL_AudioStream* voice : voices_) {
        if (!voice || !Idle(voice)) continue;
        const SDL_AudioSpec spec{SDL_AUDIO_S16, 1, sound->rate};
        SDL_SetAudioStreamFormat(voice, &spec, nullptr);
        SDL_SetAudioStreamGain(voice, gain);
        SDL_PutAudioStreamData(voice, sound->samples.data(), static_cast<int>(sound->samples.size() * 2));
        SDL_FlushAudioStream(voice);
        sound->last = now;
        SDL_LogDebug(SDL_LOG_CATEGORY_APPLICATION, "sound %s", tag.c_str());
        return;
    }
}

void Audio::PlayFile(const std::string& path) {
    if (!narration_) return;
    if (SDL_GetAudioStreamQueued(narration_) > 0) SDL_LogDebug(SDL_LOG_CATEGORY_APPLICATION, "voice stopped");
    SDL_ClearAudioStream(narration_);
    if (path.empty() || voice_gain_ <= 0) return;
    const Sound* sound = Load(path);
    if (sound->samples.empty()) return;
    const SDL_AudioSpec spec{SDL_AUDIO_S16, 1, sound->rate};
    SDL_SetAudioStreamFormat(narration_, &spec, nullptr);
    SDL_SetAudioStreamGain(narration_, voice_gain_);
    SDL_PutAudioStreamData(narration_, sound->samples.data(), static_cast<int>(sound->samples.size() * 2));
    SDL_FlushAudioStream(narration_);
    SDL_LogDebug(SDL_LOG_CATEGORY_APPLICATION, "voice %s", path.c_str());
}

void Audio::Start(const std::string& tag) {
    if (tag.empty()) return;
    // The `music_theme` entry of the registry points to a file that does not exist: the chosen theme applies.
    next_ = tag == "music_theme" ? theme_ : tag;
}

void Audio::SetConversation(const std::vector<std::string>& portraits) {
    std::string theme = manager_.ThemeFile(portraits);
    std::replace(theme.begin(), theme.end(), '\\', '/');
    const bool changed = theme != theme_;
    theme_ = std::move(theme);
    // A different theme takes the place of the current one (same priority).
    if (changed && manager_.Current() == MusicState::ConversationTheme) Start("music_theme");
}

void Audio::RequestMusic(MusicState state) {
    if (music_gain_ > 0 && state < manager_.Current()) Start(manager_.Request(state, dice_));
}

void Audio::Update(const MusicSituation& situation, double seconds) {
    if (!device_ || !music_) return;
    // [Read] 0x00177900: with music at 0 the track stops; when the volume is raised again another one is chosen.
    if (music_gain_ <= 0) {
        manager_.Disable();
        SDL_ClearAudioStream(music_);
        next_.clear();
        playing_ = false;
        return;
    }
    MusicState wanted = cMusicManager::Choose(situation);
    // [Verified] the screens ask for the track when they open; "about to win or lose" is computed only when a track
    // ends (0x0013a518 has no other callers). Tracks are not repeated: when one ends, it is recomputed.
    if (wanted == MusicState::AboutToWin || wanted == MusicState::AboutToLose) wanted = MusicState::Background;
    if (wanted < manager_.Current()) {
        Start(manager_.Request(wanted, dice_));
    } else if (next_.empty() && manager_.Current() != MusicState::None && (!playing_ || Idle(music_))) {
        // A track that was not read counts as finished too: it must not block the priority.
        playing_ = false;
        Start(manager_.TrackFinished(situation, dice_));
    }
    if (next_.empty()) return;
    // Reading starts at once, during the fade.
    const Sound* sound = Track(next_);
    // [Read] 0x001f0b40: the new track waits for the end of the previous one's fade.
    if (playing_) {
        fade_ = std::max(0.0f, fade_ - static_cast<float>(seconds) / kFadeSeconds);
        SDL_SetAudioStreamGain(music_, music_gain_ * fade_);
        if (fade_ > 0) return;
    }
    if (!sound) return;
    SDL_LogDebug(SDL_LOG_CATEGORY_APPLICATION, "track %s", next_.c_str());
    next_.clear();
    SDL_ClearAudioStream(music_);
    fade_ = 1;
    SDL_SetAudioStreamGain(music_, music_gain_);
    playing_ = !sound->samples.empty();
    if (playing_) {
        SDL_PutAudioStreamData(music_, sound->samples.data(), static_cast<int>(sound->samples.size() * 2));
        SDL_FlushAudioStream(music_);
    }
}

void Audio::SetVolumes(int music, int effects, int voices, bool narrating) {
    music_gain_ = VolumeGain(music) / (narrating ? 3 : 1);
    effects_gain_ = VolumeGain(effects);
    voice_gain_ = VolumeGain(voices);
    if (narration_) SDL_SetAudioStreamGain(narration_, voice_gain_);
    if (music_) SDL_SetAudioStreamGain(music_, music_gain_ * (next_.empty() ? 1 : fade_));
}

}  // namespace wargstone::port
