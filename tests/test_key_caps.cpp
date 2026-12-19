// Keyboard symbols: which keys stand for the pad images, when they are shown and where they go.
#include <cstdio>
#include <string>
#include <vector>

#include "KeyBindings.hpp"
#include "KeyCap.hpp"

using namespace wargstone::port;

namespace {

int failures = 0;

void Check(bool good, const char* what) {
    if (!good) std::printf("FAILED: %s\n", what), ++failures;
}

SDL_Event Event(Uint32 type, Sint16 axis = 0) {
    SDL_Event event{};
    event.type = type;
    if (type == SDL_EVENT_GAMEPAD_AXIS_MOTION) event.gaxis.value = axis;
    return event;
}

}  // namespace

int main() {
    KeyBindings bindings;
    using Caps = std::vector<std::string>;
    Check(bindings.Caps("img_gamepad_a") == Caps{"SPACE"}, "cross");
    Check(bindings.Caps("img_gamepad_b") == Caps{"ESC"}, "triangle");
    Check(bindings.Caps("img_gamepad_l") == Caps{"Q"}, "L1");
    Check(bindings.Caps("img_gamepad_lt") == Caps{"1"}, "L2");
    Check(bindings.Caps("img_gamepad_back") == Caps{"TAB"}, "select");
    Check(bindings.Caps("img_gamepad_dpad_ud") == Caps{"W", "S"}, "d-pad");
    Check(bindings.Caps("img_gamepad_buttact").empty(), "a button background is not a pad button");
    Check(bindings.Caps("img_backdrop").empty(), "other images");
    bindings.Assign(4, SDLK_LSHIFT);
    Check(bindings.Caps("img_gamepad_a") == Caps{"SHIFT"}, "reassigned key");

    InputDevice device;
    device.set_keyboard(false);
    device.See(Event(SDL_EVENT_KEY_DOWN));
    Check(device.keyboard(), "a key");
    device.See(Event(SDL_EVENT_GAMEPAD_AXIS_MOTION, 3000));
    Check(device.keyboard(), "a loose stick");
    device.See(Event(SDL_EVENT_GAMEPAD_AXIS_MOTION, -20000));
    Check(!device.keyboard(), "a pushed stick");
    device.See(Event(SDL_EVENT_KEY_DOWN));
    device.See(Event(SDL_EVENT_GAMEPAD_BUTTON_DOWN));
    Check(!device.keyboard(), "a pad button");

    const SDL_FRect icon{100, 10, 30, 30};
    Check(KeyHeight(30) == 24 && KeyHeight(69) == 32, "a key is smaller than its icon");
    Check(KeyWidth(10, 30) == 30, "a letter is square");
    Check(KeyPlace(icon, 30, 30, false).x == 100, "a square key takes the icon's place");
    Check(KeyPlace(icon, 70, 30, false).x == 60, "a long key grows to the left");
    Check(KeyPlace(icon, 70, 30, true).x == 100, "or to the right");

    const auto pixels = KeyCapPixels();
    Check(pixels[3] == 0, "rounded corner");
    Check(pixels[(kKeySide * kKeySide / 2 + kKeySide / 2) * 4 + 3] == 255, "opaque face");

    if (!failures) std::printf("key caps: all good\n");
    return failures ? 1 : 0;
}
