// Impostazioni: cOptionsManager (nome originale, RTTI); metodi e campi nostri. Evidenze: docs/analysis/audio.md
#pragma once

#include <algorithm>

namespace wargstone {

constexpr int kVolumeLevels = 6;  // 0 = muto

// [Letta] 0x002a1700 e 0x002a1730 (tabelle uguali a 0x002c0598 e 0x002c05b0): livello fuori scala riportato dentro.
constexpr float VolumeGain(int level) { return static_cast<float>(std::clamp(level, 0, 5)) / 5.0f; }

// Valori di partenza [Letti] in 0x001775a8 e 0x001776b8; il commento dà lo scostamento nel gioco.
struct cOptionsManager {
    int music_volume = 4;   // +0x00; a 0 la musica si ferma (0x00177900)
    int sfx_volume = 4;     // +0x04
    bool tutorials = true;  // +0x10
    bool rumble = true;     // 0x00341444
    bool autosave = true;
};

}  // namespace wargstone
