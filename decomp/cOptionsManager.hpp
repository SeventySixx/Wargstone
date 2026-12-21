// Settings: cOptionsManager (original name, RTTI); methods and fields are ours. Evidence: docs/public/TECHNICAL_NOTES.md
#pragma once

#include <algorithm>

namespace wargstone {

constexpr int kVolumeLevels = 6;  // 0 = mute

// [Read] 0x002a1700 and 0x002a1730 (equal tables at 0x002c0598 and 0x002c05b0): out-of-scale level brought back inside.
constexpr float VolumeGain(int level) { return static_cast<float>(std::clamp(level, 0, 5)) / 5.0f; }

// Initial values [Read] in 0x001775a8 and 0x001776b8; the comment gives the offset in the game.
struct cOptionsManager {
    int music_volume = 4;   // +0x00; at 0 the music stops (0x00177900)
    int sfx_volume = 4;     // +0x04
    bool tutorials = true;  // +0x10
    bool rumble = true;     // 0x00341444
    bool autosave = true;
};

}  // namespace wargstone
