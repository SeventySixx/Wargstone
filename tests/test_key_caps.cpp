// Keyboard symbols: which keys stand for the pad images, when they are shown and where they go.
#include <cstdio>
#include <string>
#include <vector>

#include "KeyBindings.hpp"
#include "KeyCap.hpp"
#include "Pointer.hpp"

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

    device.set_keyboard(false);
    SDL_Event mouse = Event(SDL_EVENT_MOUSE_MOTION);
    mouse.motion.xrel = 1;
    device.See(mouse);
    Check(!device.keyboard(), "a touch of the desk");
    mouse.motion.xrel = 8;
    device.See(mouse);
    Check(device.keyboard(), "a moved mouse");

    Check(PadCommand("img_gamepad_b") == "b" && PadCommand("img_gamepad_lt") == "left_trigger", "symbols to commands");
    Check(PadCommand("img_gamepad_buttact").empty() && PadCommand("img_backdrop").empty(), "not symbols");
    const Area area{10, 20, 30, 40};
    Check(area.Holds(10, 20) && !area.Holds(40, 20) && !area.Holds(10, 60), "the edges of an area");

    ScrollBar bar{{800, 100, 20, 260}, 0, 10};
    Check(bar.ThumbTop() == 120 && bar.RowAt(120) == 0 && bar.RowAt(0) == 0, "the thumb at the top");
    bar.first = 10;
    Check(bar.ThumbTop() == 320 && bar.RowAt(320) == 10 && bar.RowAt(900) == 10, "the thumb at the bottom");
    Check(bar.RowAt(220) == 5, "half way");

    Check(BoardCell(312, 196) == Cell{0, 0} && BoardCell(711, 595) == Cell{7, 7}, "the corners of the board");
    Check(!BoardCell(311, 300) && !BoardCell(400, 596), "off the board");
    Check(Towards({3, 3}, {6, 4}) == Cell{4, 3} && Towards({3, 3}, {3, 0}) == Cell{3, 2}, "towards a neighbour");

    Check(ScrollEdge(500, 400, 1024, 768).x == 0 && ScrollEdge(500, 400, 1024, 768).y == 0, "no scroll in the middle");
    Check(ScrollEdge(10, 750, 1024, 768).x == -1 && ScrollEdge(10, 750, 1024, 768).y == 1, "scroll at a corner");
    Check(ScrollEdge(1000, 20, 1024, 768).x == 1 && ScrollEdge(1000, 20, 1366, 768).x == 0, "the right edge moves in 16:9");

    Check(MapBox(false, false).Holds(100, 100) && !MapBox(true, false).Holds(100, 100), "the hero box of the map");
    Check(MapBox(true, true).Holds(1300, 20) && !MapBox(false, true).Holds(600, 100), "the boxes in 16:9");

    Check(MapBox(false, true).Holds(80, 100) && MapPortrait(true).Holds(80, 100) && !MapPortrait(false).Holds(200, 100),
          "the portrait of the map");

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
