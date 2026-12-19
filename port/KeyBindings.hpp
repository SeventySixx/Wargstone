// Port addition: which keyboard key stands for each pad command. It is changed from the F1 menu.
#pragma once

#include <SDL3/SDL.h>

#include <array>
#include <string>
#include <utility>
#include <vector>

#include "Language.hpp"
namespace wargstone::port {

struct KeyBinding {
    const char* action;  // the command's name in the game's menus
    const char* setting;  // the entry in settings.txt
    const char* label;
    SDL_Keycode standard;
};

// Layout chosen by the user. Arrows, Enter, Esc and Backspace always work and cannot be reassigned.
inline constexpr std::array<KeyBinding, 14> kBindings{{
    {"up", "key_up", "Up", SDLK_W},
    {"down", "key_down", "Down", SDLK_S},
    {"left", "key_left", "Left", SDLK_A},
    {"right", "key_right", "Right", SDLK_D},
    {"a", "key_cross", "Cross", SDLK_SPACE},
    {"b", "key_triangle", "Triangle (back)", SDLK_ESCAPE},
    {"x", "key_square", "Square", SDLK_F},
    {"y", "key_circle", "Circle (more info)", SDLK_R},
    {"left_bumper", "key_l1", "L1", SDLK_Q},
    {"right_bumper", "key_r1", "R1", SDLK_E},
    {"left_trigger", "key_l2", "L2", SDLK_1},
    {"right_trigger", "key_r2", "R2", SDLK_3},
    {"start", "key_start", "Start (pause)", SDLK_P},
    {"back", "key_select", "Select", SDLK_TAB},
}};

class KeyBindings {
public:
    KeyBindings() { Reset(); }
    void Reset() {
        for (std::size_t i = 0; i < kBindings.size(); ++i) keys_[i] = kBindings[i].standard;
    }
    static bool Reserved(SDL_Keycode key) {
        return key == SDLK_F1 || key == SDLK_F12 || key == SDLK_UP || key == SDLK_DOWN || key == SDLK_LEFT || key == SDLK_RIGHT ||
               key == SDLK_RETURN || key == SDLK_KP_ENTER || key == SDLK_BACKSPACE || key == SDLK_ESCAPE;
    }
    SDL_Keycode Key(std::size_t index) const { return keys_[index]; }
    // Triangle stays on Esc.
    static bool Fixed(std::size_t index) { return kBindings[index].standard == SDLK_ESCAPE; }
    // If the key was already used by another command, the two are swapped.
    void Assign(std::size_t index, SDL_Keycode key) {
        if (Fixed(index) || Reserved(key)) return;
        for (SDL_Keycode& other : keys_) {
            if (other == key) other = keys_[index];
        }
        keys_[index] = key;
    }
    // The command of a key, or an empty string.
    std::string Action(SDL_Keycode key) const {
        if (key == SDLK_UP) return "up";
        if (key == SDLK_DOWN) return "down";
        if (key == SDLK_LEFT) return "left";
        if (key == SDLK_RIGHT) return "right";
        if (key == SDLK_RETURN) return "a";
        if (key == SDLK_BACKSPACE || key == SDLK_ESCAPE) return "b";
        for (std::size_t i = 0; i < kBindings.size(); ++i) {
            if (keys_[i] == key) return kBindings[i].action;
        }
        return "";
    }
    std::string Name(std::size_t index) const {
        const SDL_Keycode key = keys_[index];
        if (key == SDLK_SPACE) return Tr("Space");
        if (key == SDLK_ESCAPE) return "Esc";
        return SDL_GetKeyName(key);
    }
    // The label on the key cap of command `index`: the key's name in capitals, in English for every language.
    std::string Cap(std::size_t index) const {
        const SDL_Keycode key = keys_[index];
        // Shorter than SDL's names, so that the key stays small.
        static constexpr std::pair<SDL_Keycode, const char*> kShort[] = {
            {SDLK_ESCAPE, "ESC"},   {SDLK_LSHIFT, "SHIFT"}, {SDLK_RSHIFT, "R SHIFT"}, {SDLK_LCTRL, "CTRL"},
            {SDLK_RCTRL, "R CTRL"}, {SDLK_LALT, "ALT"},     {SDLK_RALT, "R ALT"},     {SDLK_MODE, "ALT GR"},
            {SDLK_CAPSLOCK, "CAPS"}};
        for (const auto& [code, label] : kShort) {
            if (key == code) return label;
        }
        // Letters, digits and signs are their own label; SDL's name for them goes through the keyboard layout.
        std::string name = key > ' ' && key < 127 ? std::string(1, static_cast<char>(key)) : SDL_GetKeyName(key);
        if (name.starts_with("Keypad ")) name.replace(0, 7, "NUM ");
        for (char& c : name) {
            if (c >= 'a' && c <= 'z') c = static_cast<char>(c - 'a' + 'A');
        }
        return name;
    }
    // The keys shown in place of a pad image (`img_gamepad_*` of Assets.xml); none for any other image.
    std::vector<std::string> Caps(const std::string& tag) const {
        static constexpr std::pair<const char*, const char*> kImages[] = {
            {"a", "a"},           {"b", "b"},            {"x", "x"},              {"y", "y"},
            {"l", "left_bumper"}, {"r", "right_bumper"}, {"lt", "left_trigger"}, {"rt", "right_trigger"},
            {"back", "back"},     {"start", "start"},    {"dpad_ud", "up"},       {"dpad_ud", "down"}};
        std::vector<std::string> caps;
        if (!tag.starts_with("img_gamepad_")) return caps;
        for (const auto& [image, action] : kImages) {
            if (tag.compare(12, std::string::npos, image) != 0) continue;
            for (std::size_t i = 0; i < kBindings.size(); ++i) {
                if (std::string(action) == kBindings[i].action) caps.push_back(Cap(i));
            }
        }
        return caps;
    }
    // True if direction `index` (0..3, in the order of kBindings) is held with the reassignable key.
    bool Held(std::size_t index, const bool* keys) const { return keys[SDL_GetScancodeFromKey(keys_[index], nullptr)]; }

private:
    std::array<SDL_Keycode, kBindings.size()> keys_{};
};

}  // namespace wargstone::port
