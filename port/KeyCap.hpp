// Port addition: the keyboard key drawn in place of the pad button when the keyboard was used last. The art is the
// port's own: a flat keycap (rounded square, four bevels, lighter face) computed here.
#pragma once

#include <SDL3/SDL.h>

#include <algorithm>
#include <array>
#include <cmath>
#include <cstddef>
#include <cstdint>
#include <cstdlib>
#include <vector>

namespace wargstone::port {

// The template is one square key cut in three: left cap, middle column (stretched to the label) and right cap.
inline constexpr int kKeySide = 64;
inline constexpr int kKeyCap = 31;     // width of each cap
inline constexpr int kKeyCentre = 2;   // width of the middle piece

// RGBA pixels of the square template, top row first.
inline std::vector<std::uint8_t> KeyCapPixels() {
    constexpr float kOuterRadius = 10, kBevel = 7, kFaceRadius = 5;
    struct Colour {
        float r, g, b;
    };
    constexpr Colour kFace{80, 81, 83}, kTop{109, 110, 114}, kLeft{92, 94, 95}, kRight{50, 50, 51}, kBottom{43, 43, 44};
    const auto inside = [](float x, float y, float margin, float radius) {
        const float low = margin + radius, high = kKeySide - margin - radius;
        const float dx = std::max({low - x, x - high, 0.0f}), dy = std::max({low - y, y - high, 0.0f});
        return x >= margin && y >= margin && x <= kKeySide - margin && y <= kKeySide - margin &&
               dx * dx + dy * dy <= radius * radius;
    };
    constexpr int kSamples = 4;  // per side, against jagged edges
    std::vector<std::uint8_t> pixels(kKeySide * kKeySide * 4);
    for (int py = 0; py < kKeySide; ++py) {
        for (int px = 0; px < kKeySide; ++px) {
            float r = 0, g = 0, b = 0;
            int covered = 0;
            for (int s = 0; s < kSamples * kSamples; ++s) {
                const float x = px + (static_cast<float>(s % kSamples) + 0.5f) / kSamples;
                const float y = py + (static_cast<float>(s / kSamples) + 0.5f) / kSamples;
                if (!inside(x, y, 0, kOuterRadius)) continue;
                Colour colour = kFace;
                if (!inside(x, y, kBevel, kFaceRadius)) {
                    // The nearest side gives the bevel: the seams are the diagonals.
                    const float top = y, bottom = kKeySide - y, left = x, right = kKeySide - x;
                    const float nearest = std::min({top, bottom, left, right});
                    colour = nearest == top ? kTop : nearest == bottom ? kBottom : nearest == left ? kLeft : kRight;
                }
                r += colour.r, g += colour.g, b += colour.b;
                ++covered;
            }
            std::uint8_t* out = &pixels[static_cast<std::size_t>(py * kKeySide + px) * 4];
            if (!covered) continue;
            out[0] = static_cast<std::uint8_t>(r / covered);
            out[1] = static_cast<std::uint8_t>(g / covered);
            out[2] = static_cast<std::uint8_t>(b / covered);
            out[3] = static_cast<std::uint8_t>(255 * covered / (kSamples * kSamples));
        }
    }
    return pixels;
}

// A key is four fifths of the icon it stands for, which counts up to 40 points.
inline float KeyHeight(float icon_height) { return std::min(icon_height, 40.0f) * 0.8f; }

// Width of a key `height` high for a label `label` wide: square at least.
inline float KeyWidth(float label, float height) { return std::max(height, label + height * 0.6f); }

// Where a key `width` wide goes in the place of a pad icon. A key that does not fit keeps the icon's right edge,
// because the text follows the icon; `keep_left` is for the icons that follow their text.
inline SDL_FRect KeyPlace(const SDL_FRect& icon, float width, float height, bool keep_left) {
    const float x = width <= icon.w ? icon.x + (icon.w - width) / 2 : keep_left ? icon.x : icon.x + icon.w - width;
    return {x, icon.y + (icon.h - height) / 2, width, height};
}

// Which device was used last: its symbols are the ones shown.
class InputDevice {
public:
    bool keyboard() const { return keyboard_; }
    void set_keyboard(bool keyboard) { keyboard_ = keyboard; }
    void See(const SDL_Event& event) {
        if (event.type == SDL_EVENT_KEY_DOWN && !event.key.repeat) keyboard_ = true;
        if (event.type == SDL_EVENT_GAMEPAD_BUTTON_DOWN) keyboard_ = false;
        // The mouse goes with the keyboard; a touch of the desk does not.
        if (event.type == SDL_EVENT_MOUSE_BUTTON_DOWN ||
            (event.type == SDL_EVENT_MOUSE_MOTION && std::abs(event.motion.xrel) + std::abs(event.motion.yrel) >= 3)) {
            keyboard_ = true;
        }
        // Sticks and triggers count beyond a quarter of the travel, so that a loose stick does not.
        if (event.type == SDL_EVENT_GAMEPAD_AXIS_MOTION && std::abs(static_cast<int>(event.gaxis.value)) > 8192) {
            keyboard_ = false;
        }
    }

private:
    bool keyboard_ = true;
};

}  // namespace wargstone::port
