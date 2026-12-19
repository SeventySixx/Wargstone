// The Citadel (cCityMenu, RTTI).
#pragma once

#include <optional>
#include <utility>
#include <vector>

#include "../Citadel.hpp"
#include "cSageMenu.hpp"

namespace wargstone {

// The construction animation (`img_citybuildeffect`, 0x00107230): the building's figures, which by now is seen on the
// background, stay on top growing around their centre and fading. [Read] 0x00107118: two quadratic Bézier curves 0.8 s
// long, scale 1 -> 2 -> 2.5 and opacity 255 -> 80 -> 0. [Verified in game] normal blending. The enlargement applies to
// the texture crop (about half of the figure on screen), placed in the widget's corner:
// at 1 the copy is small and at the top left, and only at 2 it has the building's size.
struct BuildEffect {
    static constexpr float kSeconds = 0.8f;
    static float Scale(float seconds);  // 1..2,5
    static float Alpha(float seconds);  // 1..0

    struct Rect {
        int x, y, width, height;
    };
    // [Read] 0x001073e4: where the copy falls, from the widget's corner and the size of the crop.
    static Rect Place(int x, int y, int source_width, int source_height, float scale);
};

class cCityMenu : public cSageMenu {
public:
    void Retext(const TextLibrary&) override { Refresh(); }  // port
    explicit cCityMenu(int hero) : cSageMenu("CityMenu"), hero_(hero) {}
    void OnOpen() override;           // 0x001058f0
    void OnCommand(int id) override;  // 0x001059c0
    void OnFocusMoved() override { Describe(); }
    void OnFocusBack() override;  // [Verified in game] coming back from an activity the choice starts again from the first
    void ShowGeneralHelp();       // the generic line instead of that of the chosen button
    // The building just erected, only once: whoever draws starts its animation.
    std::optional<Building> TakeBuilt() { return std::exchange(built_, std::nullopt); }
    static const std::vector<const char*>& Pictures(Building building);  // the names of its widgets

private:
    void Refresh();  // 0x001067d0, 0x00106680, 0x00106db8, 0x00106fb8
    void Describe();  // the lines at the top right, according to the chosen button
    SaveHero& Hero();

    int hero_;
    std::optional<Building> built_;
    std::vector<Building> offered_;  // building of each `butt_build` button
};

}  // namespace wargstone
