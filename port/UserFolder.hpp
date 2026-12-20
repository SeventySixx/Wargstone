// Port addition: where the program keeps everything it writes (data, saves, remastered pictures, log).
#pragma once

#include <SDL3/SDL.h>

#include <filesystem>

namespace wargstone::port {

// The data folder given by RecompLauncher (`RECOMPLAUNCHER_DATA`), otherwise the usual per-user one
// (%APPDATA%/Wargstone/Wargstone on Windows). Empty if neither is there.
inline std::filesystem::path UserFolder() {
    const auto path = [](const char* utf8) { return std::filesystem::path(reinterpret_cast<const char8_t*>(utf8)); };
    if (const char* given = SDL_getenv("RECOMPLAUNCHER_DATA"); given && *given) return path(given);
    std::filesystem::path folder;
    if (char* pref = SDL_GetPrefPath("Wargstone", "Wargstone")) {
        folder = path(pref);
        SDL_free(pref);
    }
    return folder;
}

inline bool FromLauncher() {
    const char* given = SDL_getenv("RECOMPLAUNCHER_DATA");
    return given && *given;
}

}  // namespace wargstone::port
