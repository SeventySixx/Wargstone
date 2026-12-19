// Aggiunta del porting: quale tasto della tastiera vale per ciascun comando del pad. Si cambia dal menu F1.
#pragma once

#include <SDL3/SDL.h>

#include <array>
#include <string>

#include "Language.hpp"
namespace wargstone::port {

struct KeyBinding {
    const char* action;  // il nome del comando nei menu del gioco
    const char* setting;  // la voce in settings.txt
    const char* label;
    SDL_Keycode standard;
};

// Disposizione scelta dall'utente. Frecce, Invio, Esc e Backspace valgono sempre e non si riassegnano.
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
    // Il triangolo resta su Esc.
    static bool Fixed(std::size_t index) { return kBindings[index].standard == SDLK_ESCAPE; }
    // Se il tasto serviva già a un altro comando, i due si scambiano.
    void Assign(std::size_t index, SDL_Keycode key) {
        if (Fixed(index) || Reserved(key)) return;
        for (SDL_Keycode& other : keys_) {
            if (other == key) other = keys_[index];
        }
        keys_[index] = key;
    }
    // Il comando di un tasto, o una stringa vuota.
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
    // Vero se si tiene premuta la direzione `index` (0..3, nell'ordine di kBindings) col tasto riassegnabile.
    bool Held(std::size_t index, const bool* keys) const { return keys[SDL_GetScancodeFromKey(keys_[index], nullptr)]; }

private:
    std::array<SDL_Keycode, kBindings.size()> keys_{};
};

}  // namespace wargstone::port
