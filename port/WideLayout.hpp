// Port addition: the battle in 16:9 (1366x768), layout approved by the user. The program always reasons in the game's
// 4:3 coordinates; here it says where each one ends up.
#pragma once

#include <SDL3/SDL.h>

namespace wargstone::port::wide {

constexpr float kWidth = 1366;
constexpr float kShift = kWidth - 1024;      // the enemy's box goes to the right edge
constexpr float kCentre = kShift / 2;        // the 4:3 screens stay centred
constexpr float kScale = 1.36f;              // cells of 68 instead of 50
constexpr float kGridX = 411, kGridY = 130;  // corner of the grid
constexpr float kGridSide = 8 * 50 * kScale;
constexpr float kShiftX = kGridX - 312 * kScale, kShiftY = kGridY - 196 * kScale;

// True for the 4:3 points in the grid area, which is enlarged.
inline bool InGrid(float x, float y) { return x >= 303 && x < 721 && y >= 190 && y < 600; }

// The board's writings: includes those born just above the first row.
inline bool OnBoard(float x, float y) { return x >= 303 && x < 721 && y >= 150 && y < 600; }

// The 4:3 point of the board which, enlarged with it, ends up at `at`.
inline SDL_FPoint ToBoard(SDL_FPoint at) { return {(at.x - kShiftX) / kScale, (at.y - kShiftY) / kScale}; }

// The boxes stay at the edges, the grid is enlarged, the rest of the central area moves to the centre.
inline SDL_FPoint Place(float x, float y) {
    if (x >= 721) return {x + kShift, y};
    if (x < 303) return {x, y};
    if (InGrid(x, y)) return {x * kScale + kShiftX, y * kScale + kShiftY};
    return {x + kCentre, y};
}

}  // namespace wargstone::port::wide
