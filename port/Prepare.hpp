// Port addition: the first-run work without a window, for RecompLauncher (`--prepare`).
#pragma once

#include <filesystem>

namespace wargstone::port {

class Remaster;

struct PrepareOptions {
    std::filesystem::path image;  // the player's disc image; empty: only what is already installed is used
    std::filesystem::path data;   // where the game data go
    Remaster* remaster = nullptr;  // nullptr: no remastered pictures to make
};

// Installs the data and makes the pictures, printing `progress FRACTION TEXT` lines. Returns the exit code. When the
// work is done it leaves `data`/prepared.txt. Pictures that cannot be made are not an error: the game does without.
int Prepare(const PrepareOptions& options);

// True if `data` holds what Prepare leaves.
bool Prepared(const std::filesystem::path& data);

}  // namespace wargstone::port
