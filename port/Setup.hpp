// Port addition: the first-run window, when the game data or the remastered pictures are not there yet. The graphics are ours (the game's are on
// the disc, which has not been read yet): only the logo and shapes drawn here.
#pragma once

#include <SDL3/SDL.h>

#include <filesystem>
#include <string>

namespace wargstone::port {

class Remaster;

struct SetupOptions {
    std::filesystem::path destination, logo;
    std::filesystem::path image;  // tests: install this file at once
    std::string shot;             // tests: save the screen here and exit
    // Makes the remastered pictures once the data are there (nullptr: none to make).
    Remaster* remaster = nullptr;
    // One line for every start on which they failed; removed when they are all made.
    std::filesystem::path failed;
    bool installed = false;         // the data are already there: only the pictures are missing
};

// True if the data are installed and "Play" was pressed; false if the window was closed.
bool RunSetup(SDL_Window* window, SDL_Renderer* renderer, const SetupOptions& options);

}  // namespace wargstone::port
