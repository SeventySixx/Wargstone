// The scrolling names of the end credits (`CreditsMenu`, callback `img_credits`).
// [Verified in game] with `tools/inject_credits.py`: 0x0010e7c8 draws them, 0x0010e720 scrolls them; see
// `tools/credits.py`.
#pragma once

#include <SDL3/SDL.h>

#include <filesystem>
#include <string>
#include <vector>

#include "Graphics.hpp"

namespace wargstone::port {

// How solid a row is, `line` points below the top of the roll: it fades in at the bottom and out at the top.
inline float CreditsAlpha(int line) {
    if (line < 126) return static_cast<float>(line * 255 / 125) / 255;
    if (line >= 390 && line < 516) return static_cast<float>(255 - (line - 390) * 255 / 125) / 255;
    return 1;
}

class CreditsRoll {
public:
    // `the_end`: the word put first at the end of the story, empty otherwise.
    void Open(const std::filesystem::path& data, const std::string& the_end);
    void Close() { open_ = false, finished_ = false; }
    bool open() const { return open_; }
    void Update(double seconds) { scroll_ -= seconds * 40; }
    // `area`: the rectangle of `img_credits`.
    void Draw(Graphics& graphics, const SDL_FRect& area);
    // [Read] 0x0010e7c8, 0x0010e720: once no row is left below the top, the menu closes by itself.
    bool finished() const { return finished_; }

private:
    struct Row {
        std::string text;
        const char* font;  // nullptr: an empty row
    };
    std::vector<Row> rows_;
    double scroll_ = 0;
    bool open_ = false;
    bool finished_ = false;
};

}  // namespace wargstone::port
