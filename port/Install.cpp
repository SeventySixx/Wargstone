#include "Install.hpp"

#include <SDL3/SDL.h>
#include <libchdr/chd.h>

#include <algorithm>
#include <array>
#include <cstdint>
#include <cstdio>
#include <cstring>
#include <fstream>
#include <memory>
#include <optional>
#include <stdexcept>
#include <vector>

#include "Language.hpp"

namespace wargstone::port {

namespace {

namespace fs = std::filesystem;
using Bytes = std::vector<std::uint8_t>;

constexpr std::size_t kSector = 2048;
constexpr const char* kExecutable = "SLES_549.95";  // the only analysed version (PAL)

// The error to show to the player: the English key of Tr().
struct Failure : std::runtime_error {
    using std::runtime_error::runtime_error;
};

std::uint32_t Word(const std::uint8_t* at) {
    return at[0] | at[1] << 8 | at[2] << 16 | static_cast<std::uint32_t>(at[3]) << 24;
}

std::string Utf8(const fs::path& path) {
    const std::u8string text = path.u8string();
    return {text.begin(), text.end()};
}

std::FILE* Open(const fs::path& path) {
#ifdef _WIN32
    return _wfopen(path.c_str(), L"rb");
#else
    return std::fopen(path.c_str(), "rb");
#endif
}

bool Seek(std::FILE* file, std::uint64_t at, int from = SEEK_SET) {
#ifdef _WIN32
    return _fseeki64(file, static_cast<long long>(at), from) == 0;
#else
    return fseeko(file, static_cast<off_t>(at), from) == 0;
#endif
}

// libchdr opens the file with these functions, so paths with accented letters work too.
const core_file_callbacks kFileCallbacks = {
    [](void* file) -> std::uint64_t {
        std::FILE* stream = static_cast<std::FILE*>(file);
        if (!Seek(stream, 0, SEEK_END)) return static_cast<std::uint64_t>(-1);
#ifdef _WIN32
        return static_cast<std::uint64_t>(_ftelli64(stream));
#else
        return static_cast<std::uint64_t>(ftello(stream));
#endif
    },
    [](void* buffer, std::size_t size, std::size_t count, void* file) {
        return std::fread(buffer, size, count, static_cast<std::FILE*>(file));
    },
    [](void* file) { return std::fclose(static_cast<std::FILE*>(file)); },
    [](void* file, std::int64_t offset, int whence) {
        return Seek(static_cast<std::FILE*>(file), static_cast<std::uint64_t>(offset), whence) ? 0 : -1;
    },
};

// The data sectors (2048 bytes) of a CHD image (CD or DVD) or an uncompressed one (.iso, or .bin at 2352 bytes).
class Disc {
public:
    explicit Disc(const fs::path& path) {
        std::FILE* file = Open(path);
        if (!file) throw Failure("The file cannot be opened");
        std::array<char, 8> tag{};
        const bool chd = std::fread(tag.data(), 1, tag.size(), file) == tag.size() &&
                         std::memcmp(tag.data(), "MComprHD", 8) == 0;
        if (chd) {
            Seek(file, 0);
            if (chd_open_core_file_callbacks(&kFileCallbacks, file, CHD_OPEN_READ, nullptr, &chd_) != CHDERR_NONE) {
                // libchdr closes the file even when opening fails.
                throw Failure("This CHD file cannot be read");
            }
            const chd_header* header = chd_get_header(chd_);
            unit_ = header->unitbytes;
            per_hunk_ = unit_ ? header->hunkbytes / unit_ : 0;
            if (!per_hunk_) throw Failure("This CHD file cannot be read");
            hunk_.resize(header->hunkbytes);
        } else {
            file_ = file;
        }
        // Where the 2048 data bytes are: the ISO 9660 descriptor is looked for at sector 16.
        const std::vector<std::uint32_t> units = chd_ ? std::vector<std::uint32_t>{unit_}
                                                      : std::vector<std::uint32_t>{2048, 2352};
        for (const std::uint32_t unit : units) {
            for (const std::uint32_t skip : {0u, 16u, 24u}) {
                if (skip + kSector > unit) continue;
                unit_ = unit, skip_ = skip;
                std::array<std::uint8_t, kSector> sector;
                if (Read(16, sector.data()) && std::memcmp(sector.data(), "\x01" "CD001", 6) == 0) return;
            }
        }
        Close();
        throw Failure("This is not a disc image");
    }
    ~Disc() { Close(); }
    Disc(const Disc&) = delete;
    Disc& operator=(const Disc&) = delete;

    bool Read(std::uint32_t lba, std::uint8_t* out) {
        if (!chd_) {
            return Seek(file_, static_cast<std::uint64_t>(lba) * unit_ + skip_) &&
                   std::fread(out, 1, kSector, file_) == kSector;
        }
        const std::uint32_t hunk = lba / per_hunk_;
        if (hunk != cached_) {
            if (chd_read(chd_, hunk, hunk_.data()) != CHDERR_NONE) return false;
            cached_ = hunk;
        }
        std::memcpy(out, hunk_.data() + (lba % per_hunk_) * unit_ + skip_, kSector);
        return true;
    }

    // `size` bytes from sector `lba`.
    Bytes Extent(std::uint32_t lba, std::size_t size) {
        if (size > 512u << 20) throw Failure("The disc image is damaged");
        Bytes data((size + kSector - 1) / kSector * kSector);
        for (std::size_t i = 0; i * kSector < data.size(); ++i) {
            if (!Read(lba + static_cast<std::uint32_t>(i), data.data() + i * kSector)) {
                throw Failure("The disc image is damaged");
            }
        }
        data.resize(size);
        return data;
    }

private:
    void Close() {
        if (chd_) chd_close(chd_);
        if (file_) std::fclose(file_);
        chd_ = nullptr, file_ = nullptr;
    }

    chd_file* chd_ = nullptr;
    std::FILE* file_ = nullptr;
    std::uint32_t unit_ = 2048, skip_ = 0, per_hunk_ = 0, cached_ = ~0u;
    Bytes hunk_;
};

struct DiscFile {
    std::uint32_t lba = 0, size = 0;
};

// A file of the root folder (ISO 9660).
std::optional<DiscFile> RootFile(Disc& disc, const std::string& name) {
    const Bytes descriptor = disc.Extent(16, kSector);
    const Bytes root = disc.Extent(Word(&descriptor[158]), std::min<std::uint32_t>(Word(&descriptor[166]), 1 << 20));
    for (std::size_t at = 0; at < root.size();) {
        const std::size_t length = root[at];
        if (length == 0) {  // records do not cross the sector boundary
            at = (at / kSector + 1) * kSector;
            continue;
        }
        if (at + length > root.size() || length < 34 || 33u + root[at + 32] > length) break;
        std::string found(root.begin() + at + 33, root.begin() + at + 33 + root[at + 32]);
        found = found.substr(0, found.find(';'));
        if (found == name) return DiscFile{Word(&root[at + 2]), Word(&root[at + 10])};
        at += length;
    }
    return std::nullopt;
}

struct PakFile {
    std::u8string path;
    std::uint32_t sector = 0, size = 0;
};

// The names come from the archive: they must not be able to leave the destination folder.
std::u8string SafeName(const Bytes& names, std::uint32_t offset) {
    std::u8string name;
    for (std::size_t i = offset; i < names.size() && names[i]; ++i) {
        const std::uint8_t c = names[i];
        if (c < 32 || std::strchr("/\\:*?\"<>|", c)) throw Failure("The disc image is damaged");
        if (c < 128) {
            name += static_cast<char8_t>(c);
        } else {  // Latin-1
            name += static_cast<char8_t>(0xc0 | c >> 6);
            name += static_cast<char8_t>(0x80 | (c & 0x3f));
        }
    }
    if (name.empty() || name == u8"." || name == u8"..") throw Failure("The disc image is damaged");
    return name;
}

// DATA.PAK (docs/public/TECHNICAL_NOTES.md, like `tools/pak.py`).
std::vector<PakFile> PakDirectory(Disc& disc, const DiscFile& pak) {
    const Bytes header = disc.Extent(pak.lba, 16);
    const std::uint32_t data_size = Word(&header[0]), table_size = Word(&header[4]), version = Word(&header[8]),
                        table = Word(&header[12]);
    if (version != 1 || table % kSector || table_size > data_size || data_size > 16u << 20) {
        throw Failure("The disc image is damaged");
    }
    const Bytes data = disc.Extent(pak.lba + table / kSector, data_size);
    std::vector<std::uint32_t> words(table_size / 4);
    for (std::size_t i = 0; i < words.size(); ++i) words[i] = Word(&data[i * 4]);
    const Bytes names(data.begin() + table_size, data.end());

    std::vector<PakFile> files;
    std::size_t cursor = 5;
    const auto walk = [&](const auto& self, const std::u8string& prefix, std::array<std::uint32_t, 5> record,
                          int depth) -> void {
        const std::uint32_t file_count = record[1], folder_count = record[3];
        if (record[2] || record[4] || depth > 32 || file_count > words.size() || folder_count > words.size() ||
            cursor + 3ull * file_count + 5ull * folder_count > words.size()) {
            throw Failure("The disc image is damaged");
        }
        for (std::uint32_t i = 0; i < file_count; ++i, cursor += 3) {
            files.push_back({prefix + SafeName(names, words[cursor]), words[cursor + 1], words[cursor + 2]});
        }
        // The subfolder headers are contiguous; the contents follow depth first.
        std::vector<std::array<std::uint32_t, 5>> folders(folder_count);
        for (auto& folder : folders) {
            std::copy_n(words.begin() + static_cast<std::ptrdiff_t>(cursor), 5, folder.begin());
            cursor += 5;
        }
        for (const auto& folder : folders) self(self, prefix + SafeName(names, folder[0]) + u8'/', folder, depth + 1);
    };
    if (words.size() < 5) throw Failure("The disc image is damaged");
    walk(walk, u8"", {words[0], words[1], words[2], words[3], words[4]}, 0);
    return files;
}

void Save(const fs::path& path, const Bytes& data) {
    std::error_code error;
    fs::create_directories(path.parent_path(), error);
    std::ofstream out(path, std::ios::binary);
    out.write(reinterpret_cast<const char*>(data.data()), static_cast<std::streamsize>(data.size()));
    if (!out.flush()) throw Failure("Cannot write: is the drive full?");
}

// Puts back in row order the 8-bit pixels laid out as in GS memory (like `tools/ps2_texture.py`).
bool ConvertTexture(const Bytes& data, const fs::path& out) {
    if (data.size() < 10 + 1024) return false;
    const std::size_t width = data[0] | data[1] << 8, height = data[2] | data[3] << 8;
    if (data[8] != 1 || data[9] != 1 || data.size() != 10 + width * height + 1024 || !width || !height) return false;
    const std::uint8_t* clut = data.data() + 10 + width * height;
    std::array<std::array<std::uint8_t, 4>, 256> palette;
    for (std::size_t i = 0; i < 256; ++i) {
        // PS2 palette (CSM1): bits 3 and 4 of the index are swapped; full alpha is 0x80.
        const std::size_t at = ((i & ~0x18u) | ((i & 0x08) << 1) | ((i & 0x10) >> 1)) * 4;
        palette[i] = {clut[at], clut[at + 1], clut[at + 2],
                      static_cast<std::uint8_t>(std::min(clut[at + 3] * 2, 255))};
    }
    Bytes pixels(width * height * 4);
    for (std::size_t y = 0; y < height; ++y) {
        const std::size_t block_row = (y & ~std::size_t{0xf}) * width;
        const std::size_t selector = (((y + 2) >> 2) & 1) * 4;
        const std::size_t column_row = ((((y & ~std::size_t{3}) >> 1) + (y & 1)) & 7) * width * 2;
        for (std::size_t x = 0; x < width; ++x) {
            const std::size_t source = block_row + (x & ~std::size_t{0xf}) * 2 + column_row +
                                       ((x + selector) & 7) * 4 + ((y >> 1) & 1) + ((x >> 2) & 2);
            if (source >= width * height) return false;
            const auto& colour = palette[data[10 + source]];
            std::memcpy(&pixels[(y * width + x) * 4], colour.data(), 4);
        }
    }
    std::error_code error;
    fs::create_directories(out.parent_path(), error);
    SDL_Surface* surface = SDL_CreateSurfaceFrom(static_cast<int>(width), static_cast<int>(height),
                                                 SDL_PIXELFORMAT_RGBA32, pixels.data(), static_cast<int>(width * 4));
    const bool saved = surface && SDL_SavePNG(surface, Utf8(out).c_str());
    SDL_DestroySurface(surface);
    if (!saved) throw Failure("Cannot write: is the drive full?");
    return true;
}

// The disc's scripts are Lua 5.0 bytecode with 4-byte `size_t`: our Lua runs them as they are, with the string lengths
// widened to the PC's `size_t`.
class Widener {
public:
    explicit Widener(const Bytes& in) : in_(in) {}

    Bytes Run() {
        // Signature, version 5.0, little-endian, int, size_t, instruction, fields, float number.
        static constexpr std::uint8_t kHeader[14] = {0x1b, 'L', 'u', 'a', 0x50, 1, 4, 4, 4, 6, 8, 9, 9, 4};
        if (in_.size() < 18 || std::memcmp(in_.data(), kHeader, 14) != 0) return in_;  // not bytecode
        Copy(18);
        out_[7] = sizeof(std::size_t);
        Function(0);
        return out_;
    }

private:
    void Copy(std::size_t count) {
        if (count > in_.size() - at_) throw Failure("The disc image is damaged");
        out_.insert(out_.end(), in_.begin() + static_cast<std::ptrdiff_t>(at_),
                    in_.begin() + static_cast<std::ptrdiff_t>(at_ + count));
        at_ += count;
    }
    std::uint32_t Count() {
        Copy(4);
        return Word(&in_[at_ - 4]);
    }
    void String() {
        if (4 > in_.size() - at_) throw Failure("The disc image is damaged");
        const std::size_t length = Word(&in_[at_]);
        at_ += 4;
        std::uint8_t wide[sizeof(std::size_t)];
        std::memcpy(wide, &length, sizeof wide);
        out_.insert(out_.end(), wide, wide + sizeof wide);
        Copy(length);
    }
    void Function(int depth) {
        if (depth > 100) throw Failure("The disc image is damaged");
        String();  // source
        Copy(8);   // line, upvalue, parameters, vararg, stack
        Copy(4ull * Count());  // lines
        for (std::uint32_t n = Count(); n; --n) String(), Copy(8);  // local variables
        for (std::uint32_t n = Count(); n; --n) String();           // upvalue
        for (std::uint32_t n = Count(); n; --n) {                   // constants
            Copy(1);
            const std::uint8_t kind = in_[at_ - 1];
            if (kind == 3) Copy(4);
            else if (kind == 4) String();
            else if (kind != 0) throw Failure("The disc image is damaged");
        }
        for (std::uint32_t n = Count(); n; --n) Function(depth + 1);
        Copy(4ull * Count());  // instructions
    }

    const Bytes& in_;
    Bytes out_;
    std::size_t at_ = 0;
};

std::string Extension(const std::u8string& path) {
    const std::size_t dot = path.find_last_of(u8'.');
    std::string extension;
    for (std::size_t i = dot; dot != std::u8string::npos && i < path.size(); ++i) {
        extension += static_cast<char>(SDL_tolower(path[i]));
    }
    return extension;
}

std::string Line(const std::string& key, const std::string& detail) { return Tr(key) + ": " + detail; }

void Extract(const fs::path& image, const fs::path& folder, InstallProgress& progress) {
    progress.log(Line("Opening", Utf8(image.filename())));
    Disc disc(image);
    const std::optional<DiscFile> pak = RootFile(disc, "DATA.PAK");
    if (!RootFile(disc, kExecutable) || !pak) throw Failure("This is not the European version (SLES-54995)");
    progress.log(Line("Disc recognised", "Puzzle Quest (SLES-54995)"));
    const std::vector<PakFile> files = PakDirectory(disc, *pak);
    progress.log(Line("Files on the disc", std::to_string(files.size())));

    std::uint64_t total = 1, done = 0;
    for (const PakFile& file : files) total += file.size;
    int textures = 0, scripts = 0;
    for (std::size_t i = 0; i < files.size(); ++i) {
        const PakFile& file = files[i];
        if (progress.cancel) throw Failure("Installation cancelled");
        const Bytes data = disc.Extent(pak->lba + file.sector, file.size);
        const fs::path relative(file.path);
        Save(folder / "pak" / relative, data);
        const std::string extension = Extension(file.path);
        if (extension == ".png" || extension == ".jpg" || extension == ".bmp" || extension == ".tga") {
            fs::path out = folder / "png" / relative;
            out += ".png";
            if (ConvertTexture(data, out)) ++textures;
        } else if (extension == ".lua") {
            Save(folder / "lua_src" / relative, Widener(data).Run());
            ++scripts;
        }
        done += file.size;
        progress.fraction = static_cast<float>(done) / static_cast<float>(total);
        if (i % 20 == 0) progress.log(std::to_string(i + 1) + " / " + std::to_string(files.size()) + "  " +
                                      Utf8(relative.filename()));
    }
    progress.log(Line("Pictures converted", std::to_string(textures)));
    progress.log(Line("Scripts prepared", std::to_string(scripts)));
}

}  // namespace

bool HasGameData(const fs::path& folder) {
    std::error_code error;
    return !folder.empty() && fs::is_directory(folder / "pak", error) && fs::is_directory(folder / "png", error) &&
           fs::is_directory(folder / "lua_src", error);
}

bool InstallGame(const fs::path& image, const fs::path& destination, InstallProgress& progress) {
    fs::path partial = destination;
    partial += ".partial";
    std::error_code error;
    fs::remove_all(partial, error);
    try {
        Extract(image, partial, progress);
        // The folder may already exist (settings): the three data ones are moved inside, `pak` last.
        fs::create_directories(destination);
        for (const char* part : {"lua_src", "png", "pak"}) {
            fs::remove_all(destination / part);
            fs::rename(partial / part, destination / part);
        }
        fs::remove_all(partial, error);
        progress.fraction = 1;
        return true;
    } catch (const Failure& failure) {
        const std::string what = failure.what();
        progress.bad_image = !what.starts_with("Cannot write") && what != "Installation cancelled";
        progress.log(Tr(failure.what()));
    } catch (const std::exception& problem) {
        SDL_Log("installation: %s", problem.what());
        progress.log(Tr("Cannot write: is the drive full?"));
    }
    fs::remove_all(partial, error);
    return false;
}

}  // namespace wargstone::port
