// Port addition: prepares the game data from the player's disc image (.chd or .iso), without external programs. The
// result has the same layout as `analysis/`: `pak/`, `png/`, `lua_src/`.
#pragma once

#include <atomic>
#include <filesystem>
#include <functional>
#include <string>

namespace wargstone::port {

struct InstallProgress {
    std::function<void(std::string)> log;  // one line at a time, in the chosen language
    std::atomic<float> fraction{0};        // from 0 to 1
    std::atomic<bool> cancel{false};
    bool bad_image = false;  // after a failure: the file given is at fault, not the computer
};

// True if the data are in `folder` (put there by InstallGame, which makes them appear only when the work is finished).
bool HasGameData(const std::filesystem::path& folder);

// Extracts into `destination` going through `destination`.partial. In case of error it says so in the log and leaves
// nothing.
bool InstallGame(const std::filesystem::path& image, const std::filesystem::path& destination, InstallProgress& progress);

}  // namespace wargstone::port
