// Filmati `.pss` (program stream MPEG-2 della PS2): video MPEG-2 e, se c'è, audio PCM nei pacchetti privati 0xBD.
// Evidenze: docs/analysis/movies.md, docs/FORMATS.md
#pragma once

#include <cstdint>
#include <filesystem>
#include <vector>

namespace wargstone {

struct PssAudio {
    int rate = 0;
    int channels = 0;
    std::vector<std::int16_t> samples;  // interlacciati; vuoto se il filmato è muto
};

struct PssFile {
    std::vector<std::uint8_t> video;  // flusso elementare MPEG-2
    PssAudio audio;
};

// Legge e separa i flussi. Lancia std::runtime_error se il file manca o l'audio è in un formato non previsto.
PssFile LoadPss(const std::filesystem::path& path);
PssFile ParsePss(const std::vector<std::uint8_t>& data);

}  // namespace wargstone
