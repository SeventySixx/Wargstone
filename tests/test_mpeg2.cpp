// Decodifica MPEG-2 dei filmati d'avvio (`decomp/Mpeg2`, `decomp/PssFile`).
// Con `analysis/movies_ref/NOME.yuv` (prodotti da `py -3.11 tools/movies.py --reference` con ffmpeg) confronta ogni
// fotogramma: la DCT inversa è arrotondata diversamente, quindi si tollera uno scarto piccolo.
#include <cstdio>
#include <cstdlib>
#include <filesystem>
#include <fstream>

#include "Mpeg2.hpp"
#include "PssFile.hpp"

using namespace wargstone;

#define CHECK(condition) \
    do { \
        if (!(condition)) { std::printf("riga %d: %s\n", __LINE__, #condition); std::exit(1); } \
    } while (0)

int main() {
    const std::filesystem::path folder = "analysis/pak/Assets/Movies/ps2/PAL";
    if (!std::filesystem::exists(folder)) {
        std::printf("dati non estratti: filmati saltati\n");
        return 0;
    }
    struct Expected {
        const char* name;
        int frames;
        int audio_rate;  // 0 = muto
    };
    // [Verificato] con ffprobe e tools/movies.py --list
    const Expected movies[] = {{"Legal", 250, 0}, {"D3P_Logo", 130, 44100}, {"I2_Logo", 163, 44100}, {"VCS_Logo", 150, 0}, {"VE_logo", 249, 48000}};
    for (const Expected& movie : movies) {
        PssFile pss = LoadPss(folder / (std::string(movie.name) + ".pss"));
        CHECK(pss.audio.rate == movie.audio_rate);
        CHECK(pss.audio.samples.empty() == (movie.audio_rate == 0));
        Mpeg2Decoder decoder(std::move(pss.video));
        const std::filesystem::path reference = std::filesystem::path("analysis/movies_ref") / (std::string(movie.name) + ".yuv");
        std::ifstream compare(reference, std::ios::binary);
        int count = 0;
        double worst_mean = 0;
        int worst_max = 0;
        while (auto frame = decoder.Next()) {
            CHECK(frame->width == 512 && frame->height == 512);
            if (compare) {
                std::vector<char> expected(512 * 512 * 3 / 2);
                compare.read(expected.data(), static_cast<std::streamsize>(expected.size()));
                CHECK(compare);
                long long sum = 0;
                const std::vector<std::uint8_t>* planes[3] = {&frame->y, &frame->u, &frame->v};
                std::size_t offset = 0;
                for (const auto* plane : planes) {
                    for (std::size_t i = 0; i < plane->size(); ++i) {
                        const int d = std::abs(static_cast<int>((*plane)[i]) - static_cast<int>(static_cast<unsigned char>(expected[offset + i])));
                        sum += d;
                        worst_max = std::max(worst_max, d);
                    }
                    offset += plane->size();
                }
                worst_mean = std::max(worst_mean, static_cast<double>(sum) / static_cast<double>(expected.size()));
            }
            ++count;
        }
        CHECK(count == movie.frames);
        if (compare) CHECK(worst_mean < 0.1 && worst_max <= 12);
        std::printf("%s: %d fotogrammi%s\n", movie.name, count, compare ? " (confrontati con ffmpeg)" : "");
    }
    return 0;
}
