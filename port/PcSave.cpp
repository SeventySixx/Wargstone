#include "PcSave.hpp"

#include <algorithm>
#include <cstdio>
#include <cstring>
#include <fstream>
#include <iterator>
#include <optional>

#ifdef _WIN32
#include <io.h>
#else
#include <unistd.h>
#endif

namespace wargstone::port {

namespace {

namespace fs = std::filesystem;

constexpr std::uint32_t kMagic = 0x56534757;  // "WGSV"
constexpr std::uint32_t kVersion = 1, kHero = 1, kRecords = 2;
constexpr std::size_t kHeader = 20;
constexpr const char* kRecordsFile = "records.wshs";
constexpr const char* kHeroExtension = ".wshero";

fs::path With(const fs::path& path, const char* suffix) {
    fs::path other = path;
    other += suffix;
    return other;
}

struct Unpacked {
    std::uint32_t order = 0;
    std::vector<std::uint8_t> payload;
    bool newer = false;  // scritto da una versione successiva: non si tocca
};

std::vector<std::uint8_t> Pack(std::uint32_t kind, std::uint32_t order, const std::vector<std::uint8_t>& payload) {
    const std::uint32_t header[5] = {kMagic, kVersion, kind, order, static_cast<std::uint32_t>(payload.size())};
    std::vector<std::uint8_t> bytes(kHeader + payload.size() + 4);
    std::memcpy(bytes.data(), header, kHeader);
    std::copy(payload.begin(), payload.end(), bytes.begin() + kHeader);
    const std::uint32_t crc = Crc32(bytes.data(), bytes.size() - 4);
    std::memcpy(bytes.data() + bytes.size() - 4, &crc, 4);
    return bytes;
}

std::vector<std::uint8_t> Bytes(const fs::path& path) {
    std::ifstream in(path, std::ios::binary);
    return {std::istreambuf_iterator<char>(in), std::istreambuf_iterator<char>()};
}

// nullopt se manca, è troncato, il CRC non torna o il tipo è un altro.
std::optional<Unpacked> Read(const fs::path& path, std::uint32_t kind) {
    const std::vector<std::uint8_t> bytes = Bytes(path);
    if (bytes.size() < kHeader + 4) return std::nullopt;
    std::uint32_t header[5], crc = 0;
    std::memcpy(header, bytes.data(), kHeader);
    std::memcpy(&crc, bytes.data() + bytes.size() - 4, 4);
    if (header[0] != kMagic || crc != Crc32(bytes.data(), bytes.size() - 4)) return std::nullopt;
    if (header[1] > kVersion) return Unpacked{0, {}, true};
    if (header[2] != kind || header[4] != bytes.size() - kHeader - 4) return std::nullopt;
    return Unpacked{header[3], {bytes.begin() + kHeader, bytes.end() - 4}, false};
}

// Scrive i byte e li porta sul disco prima che il file prenda il nome definitivo.
bool WriteThrough(const fs::path& path, const std::vector<std::uint8_t>& bytes) {
#ifdef _WIN32
    std::FILE* file = _wfopen(path.c_str(), L"wb");
#else
    std::FILE* file = std::fopen(path.c_str(), "wb");
#endif
    if (!file) return false;
    bool ok = std::fwrite(bytes.data(), 1, bytes.size(), file) == bytes.size() && std::fflush(file) == 0;
#ifdef _WIN32
    ok = ok && _commit(_fileno(file)) == 0;
#else
    ok = ok && fsync(fileno(file)) == 0;
#endif
    return std::fclose(file) == 0 && ok;
}

bool Replace(const fs::path& path, std::uint32_t kind, std::uint32_t order, const std::vector<std::uint8_t>& payload,
             std::string& error) {
    const std::vector<std::uint8_t> bytes = Pack(kind, order, payload);
    std::error_code code;
    const bool exists = fs::exists(path, code);
    if (exists && Bytes(path) == bytes) return true;  // invariato: la copia resta quella della versione di prima
    const fs::path temporary = With(path, ".tmp");
    if (!WriteThrough(temporary, bytes)) {
        error = "scrittura non riuscita: " + path.filename().string();
        return false;
    }
    if (exists) {
        // Un file rovinato non deve prendere il posto di una copia buona: lo si mette da parte.
        if (Read(path, kind)) fs::copy_file(path, With(path, ".bak"), fs::copy_options::overwrite_existing, code);
        else fs::rename(path, With(path, ".bad"), code);
        if (code) {
            error = "copia di sicurezza non riuscita: " + code.message();
            return false;
        }
    }
    fs::rename(temporary, path, code);
    if (code) error = "file non sostituito: " + code.message();
    return !code;
}

}  // namespace

bool PcSave::HasData() const {
    std::error_code code;
    const fs::path records = folder_ / kRecordsFile;
    return fs::exists(records, code) || fs::exists(With(records, ".bak"), code);
}

PcSave::Content PcSave::Load() {
    Content content;
    files_.clear();
    std::error_code code;
    std::vector<fs::path> paths;
    for (const auto& entry : fs::directory_iterator(folder_, code)) {
        if (entry.path().extension() == kHeroExtension) paths.push_back(entry.path());
    }
    std::sort(paths.begin(), paths.end());

    struct Found {
        std::uint32_t order;
        SaveHero hero;
        fs::path path;
    };
    std::vector<Found> found;
    for (const fs::path& path : paths) {
        const std::string name = path.filename().string();
        const auto parse = [](const std::optional<Unpacked>& file) {
            return file && !file->newer ? ParseHero(file->payload) : std::nullopt;
        };
        std::optional<Unpacked> file = Read(path, kHero);
        if (file && file->newer) {
            content.problems.push_back(name + ": scritto da una versione successiva");
            continue;
        }
        std::optional<SaveHero> hero = parse(file);
        if (!hero) {
            file = Read(With(path, ".bak"), kHero);
            hero = parse(file);
            content.problems.push_back(name + (hero ? ": rovinato, usata la copia" : ": rovinato e senza copia"));
        }
        if (hero) found.push_back({file->order, std::move(*hero), path});
    }
    std::stable_sort(found.begin(), found.end(), [](const Found& a, const Found& b) { return a.order < b.order; });
    for (Found& one : found) {
        files_.push_back({one.hero.name, one.path});
        content.heroes.push_back(std::move(one.hero));
    }

    const fs::path records = folder_ / kRecordsFile;
    std::optional<Unpacked> table = Read(records, kRecords);
    if (!table && HasData()) {
        table = Read(With(records, ".bak"), kRecords);
        content.problems.push_back(std::string(kRecordsFile) + (table ? ": rovinato, usata la copia" : ": rovinato"));
    }
    if (table && !table->newer) content.records = std::move(table->payload);
    return content;
}

fs::path PcSave::NewHeroPath() const {
    std::error_code code;
    for (int number = 1;; ++number) {
        const fs::path path = folder_ / ("hero-" + std::to_string(number) + kHeroExtension);
        // Neppure i resti di un eroe cancellato o rovinato si riusano.
        bool taken = false;
        for (const char* suffix : {"", ".bak", ".bad", ".deleted"}) taken = taken || fs::exists(With(path, suffix), code);
        if (!taken) return path;
    }
}

bool PcSave::Write(const std::vector<SaveHero>& heroes, const std::vector<std::uint8_t>& records, std::string& error) {
    std::error_code code;
    fs::create_directories(folder_, code);
    if (code) {
        error = "cartella non creata: " + code.message();
        return false;
    }
    bool ok = true;
    std::vector<File> before = std::move(files_);
    files_.clear();
    for (std::size_t i = 0; i < heroes.size(); ++i) {
        const auto old = std::find_if(before.begin(), before.end(),
                                      [&](const File& file) { return file.name == heroes[i].name; });
        const fs::path path = old != before.end() ? old->path : NewHeroPath();
        if (old != before.end()) before.erase(old);
        ok = Replace(path, kHero, static_cast<std::uint32_t>(i), WriteHero(heroes[i]), error) && ok;
        files_.push_back({heroes[i].name, path});
    }
    // Quelli rimasti sono stati cancellati. La `.bak` si toglie perché non li faccia ricomparire.
    for (const File& gone : before) {
        fs::rename(gone.path, With(gone.path, ".deleted"), code);
        if (code) {
            error = "eroe non cancellato: " + code.message();
            ok = false;
            files_.push_back(gone);
        } else {
            fs::remove(With(gone.path, ".bak"), code);
        }
    }
    // Per ultima: se la scrittura si interrompe, l'importazione dal salvataggio PS2 si rifà.
    if (ok && !records.empty()) ok = Replace(folder_ / kRecordsFile, kRecords, 0, records, error);
    return ok;
}

}  // namespace wargstone::port
