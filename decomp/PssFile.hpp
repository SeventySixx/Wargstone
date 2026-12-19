// `.pss` movies (PS2 MPEG-2 program stream): MPEG-2 video and, if present, PCM audio in the private packets 0xBD.
// Evidence: docs/analysis/movies.md, docs/FORMATS.md
#pragma once

#include <cstdint>
#include <filesystem>
#include <vector>

namespace wargstone {

struct PssAudio {
    int rate = 0;
    int channels = 0;
    std::vector<std::int16_t> samples;  // interleaved; empty if the movie is silent
};

struct PssFile {
    std::vector<std::uint8_t> video;  // MPEG-2 elementary stream
    PssAudio audio;
};

// Reads and separates the streams. Throws std::runtime_error if the file is missing or the audio is in an unexpected
// format.
PssFile LoadPss(const std::filesystem::path& path);
PssFile ParsePss(const std::vector<std::uint8_t>& data);

}  // namespace wargstone
