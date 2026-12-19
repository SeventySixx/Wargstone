// PC save (D-014): one file per hero and one for the records table, in a user folder. Port addition: the game uses the
// memory card. The hero record is the game's (`WriteHero`), unchanged.
#pragma once

#include <cstdint>
#include <filesystem>
#include <string>
#include <vector>

#include "HeroSave.hpp"

namespace wargstone::port {

// Container, 32-bit little-endian integers: "WGSV", version, type (1 hero, 2 records), position in the list, bytes of
// the content, content, CRC-32 of everything before.
class PcSave {
public:
    explicit PcSave(std::filesystem::path folder) : folder_(std::move(folder)) {}

    struct Content {
        std::vector<SaveHero> heroes;       // in list order
        std::vector<std::uint8_t> records;  // empty if there is none
        std::vector<std::string> problems;  // damaged or unreadable files
    };
    // A damaged file is replaced by its `.bak` copy.
    Content Load();

    // True if something has already been saved here: the PS2 save must not be imported any more.
    bool HasData() const;

    // Rewrites only the changed files, each going through a temporary file and keeping the previous version in `.bak`.
    // A hero that is no longer there becomes `.deleted`. Heroes are recognised by name, unique in the game. False if
    // something was not written (`error` says what).
    bool Write(const std::vector<SaveHero>& heroes, const std::vector<std::uint8_t>& records, std::string& error);

private:
    struct File {
        std::u16string name;
        std::filesystem::path path;
    };

    std::filesystem::path NewHeroPath() const;

    std::filesystem::path folder_;
    std::vector<File> files_;  // the hero files read or written: the only ones that can be removed
};

}  // namespace wargstone::port
