#include "PssFile.hpp"

#include <algorithm>
#include <cstring>
#include <fstream>
#include <iterator>
#include <stdexcept>

namespace wargstone {

namespace {

constexpr std::size_t kAudioPrefix = 4;  // [Verificato] `ff a0 00 00` all'inizio di ogni pacchetto 0xBD

std::uint32_t Le32(const std::uint8_t* p) { return p[0] | (p[1] << 8) | (p[2] << 16) | (static_cast<std::uint32_t>(p[3]) << 24); }

}  // namespace

PssFile ParsePss(const std::vector<std::uint8_t>& data) {
    PssFile file;
    std::vector<std::uint8_t> audio;
    std::size_t at = 0;
    while (at + 6 <= data.size()) {
        if (data[at] != 0 || data[at + 1] != 0 || data[at + 2] != 1) {
            ++at;
            continue;
        }
        const std::uint8_t stream = data[at + 3];
        if (stream == 0xBA) {  // intestazione di pacco
            at += 14 + (data[at + 13] & 7);
            continue;
        }
        if (stream == 0xB9) break;  // fine del programma
        const std::size_t length = (data[at + 4] << 8) | data[at + 5];
        const std::size_t end = std::min(at + 6 + length, data.size());
        if ((stream >= 0xE0 && stream <= 0xEF) || stream == 0xBD) {
            const std::size_t payload = at + 9 + data[at + 8];
            if (payload <= end) {
                if (stream == 0xBD) {
                    if (payload + kAudioPrefix <= end) audio.insert(audio.end(), data.begin() + payload + kAudioPrefix, data.begin() + end);
                } else {
                    file.video.insert(file.video.end(), data.begin() + payload, data.begin() + end);
                }
            }
        }
        at += 6 + length;
    }
    if (audio.empty()) return file;

    // `SShd`: lunghezza, codifica, frequenza, canali, interleave; `SSbd`: lunghezza e dati.
    if (audio.size() < 32 || std::memcmp(audio.data(), "SShd", 4) != 0) throw std::runtime_error("PSS: audio non riconosciuto");
    const std::uint32_t header_size = Le32(&audio[4]), codec = Le32(&audio[8]);
    file.audio.rate = static_cast<int>(Le32(&audio[12]));
    file.audio.channels = static_cast<int>(Le32(&audio[16]));
    const std::uint32_t interleave = Le32(&audio[20]);
    const std::size_t body = 8 + header_size;
    if (codec != 1 || body + 8 > audio.size() || std::memcmp(&audio[body], "SSbd", 4) != 0 || file.audio.channels < 1 || interleave < 2)
        throw std::runtime_error("PSS: audio in un formato non previsto");
    const std::size_t size = std::min<std::size_t>(Le32(&audio[body + 4]), audio.size() - body - 8);
    const std::uint8_t* pcm = &audio[body + 8];
    const std::size_t channels = static_cast<std::size_t>(file.audio.channels), group = channels * interleave;
    // Canali alternati a blocchi di `interleave` byte: si riordinano campione per campione.
    for (std::size_t base = 0; base + group <= size; base += group)
        for (std::size_t sample = 0; sample < interleave; sample += 2)
            for (std::size_t channel = 0; channel < channels; ++channel) {
                const std::uint8_t* p = pcm + base + channel * interleave + sample;
                file.audio.samples.push_back(static_cast<std::int16_t>(p[0] | (p[1] << 8)));
            }
    return file;
}

PssFile LoadPss(const std::filesystem::path& path) {
    std::ifstream stream(path, std::ios::binary);
    if (!stream) throw std::runtime_error("PSS: file non trovato: " + path.string());
    const std::vector<std::uint8_t> data((std::istreambuf_iterator<char>(stream)), std::istreambuf_iterator<char>());
    return ParsePss(data);
}

}  // namespace wargstone
