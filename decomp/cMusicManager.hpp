// Choice of the music (original class cMusicManager, RTTI) and sound registry (`Assets/ps2/Assets.xml`). Method and
// field names are ours. Playback is left to whoever uses the module.
#pragma once

#include <optional>
#include <string>
#include <vector>

#include "BinaryXml.hpp"
#include "cDice.hpp"

namespace wargstone {

// [Read] 0x0013a748: the states are also priorities, the lowest number wins.
enum class MusicState {
    ConversationTheme = 0, Victory, Defeat, AboutToWin, AboutToLose, Boss, Intro, Map, Background, None = 999
};

struct SoundEntry {
    std::string tag, file, type;
    int priority = 0;
    float fade = 0;  // seconds
};

struct MusicTheme {
    std::string owner, music;
};

struct MusicBattle {
    bool boss = false;  // opponent driven by the game with the boss sign (+0x24a)
    float own_life = 1, enemy_life = 1;  // fractions of the maximum
};

// What is open, for the choice of the music.
struct MusicSituation {
    bool conversation = false, map_or_city = false, main_menu = false;
    std::optional<MusicBattle> battle;
};

class cSoundRegistry {
public:
    bool Load(const XmlElement& assets);
    const SoundEntry* Find(const std::string& tag) const;
    std::size_t Size() const { return entries_.size(); }

private:
    std::vector<SoundEntry> entries_;
};

class cMusicManager {
public:
    // [Read] 0x0013ac28: `<Themes default>` with `<Theme owner music>` rows.
    bool LoadThemes(const XmlElement& document);
    // [Read] 0x0013a8a0: theme of the first speaker whose portrait file contains an `owner` (case insensitive),
    // otherwise the default one. File path.
    std::string ThemeFile(const std::vector<std::string>& portraits) const;
    // [Read] 0x0013a430 / 0x0013a518: the state the situation requires.
    static MusicState Choose(const MusicSituation& situation);
    // [Read] 0x0013a2c0: starts only if the priority is not lower than the current one. Returns the tag of the sound to
    // start (`music_theme` for the conversation theme), or empty.
    std::string Request(MusicState state, cDice& dice);
    // [Read] 0x0013a240: when a track ends it is recomputed from scratch.
    std::string TrackFinished(const MusicSituation& situation, cDice& dice);
    // [Read] 0x0013a348 / 0x0013a3a8.
    void Disable();
    std::string Enable(const MusicSituation& situation, cDice& dice);

    MusicState Current() const { return current_; }

private:
    MusicState current_ = MusicState::None;
    bool disabled_ = false;
    std::string default_theme_;
    std::vector<MusicTheme> themes_;
};

}  // namespace wargstone
