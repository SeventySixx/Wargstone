// Port addition: the overlay options menu (F1), with the game's frame and fonts.
#pragma once

#include <functional>
#include <optional>
#include <string>
#include <utility>
#include <vector>

#include "Graphics.hpp"

namespace wargstone::port {

// A row: `value` is the text on the right (empty for a command), `change` receives -1 or +1 from left and right and 0
// from the confirm button.
struct OverlayRow {
    std::string label;
    std::function<std::string()> value;
    std::function<void(int)> change;
    bool command = false;  // has no values to scroll: no arrows
};

struct OverlayTab {
    std::string title;
    std::vector<OverlayRow> rows;
};

// A window above the menu: a job in progress or a notice.
struct OverlayPopup {
    std::string title, line, hint;
    std::function<void()> confirm;  // if present, it is a question: the confirm button runs it
};

class SettingsOverlay {
public:
    void SetTabs(std::vector<OverlayTab> tabs) { tabs_ = std::move(tabs); }
    void SetLogo(std::filesystem::path file) { logo_ = std::move(file); }
    void SetVersion(std::string version) { version_ = std::move(version); }  // shown in a corner of the box
    // `popup` says whether there is a window to show; as long as there is, `dismiss` receives its "cancel" or "close".
    void SetPopup(std::function<std::optional<OverlayPopup>()> popup, std::function<void()> dismiss) {
        popup_ = std::move(popup), dismiss_ = std::move(dismiss);
    }
    // Title and help line, for a menu other than the options (the debug one, F12).
    void SetTexts(std::string title, std::string hint) { title_ = std::move(title), hint_ = std::move(hint); }
    bool open() const { return open_; }
    void Toggle();  // while waiting for a key, F1 only cancels the wait
    // Waits for the next keyboard key and passes it to `done`; `what` is the command to assign.
    void Capture(std::string what, std::function<void(SDL_Keycode)> done) {
        what_ = std::move(what), done_ = std::move(done);
    }
    bool capturing() const { return static_cast<bool>(done_); }
    void Captured(SDL_Keycode key) {
        if (done_) std::exchange(done_, {})(key);
    }
    // The keys with the names of the game's menus: up, down, left, right, a, b, left_bumper, right_bumper.
    void Key(const std::string& key);
    // Mouse, at a point of the 4:3 page: the row under it is chosen; `click` presses a tab, a row or one of its
    // arrows, or answers a question. `graphics` measures the value, to know where the arrows are.
    void Point(const Graphics& graphics, float x, float y, bool click);
    void Wheel(int rows);  // scrolls a long tab
    void Draw(Graphics& graphics) const;

private:
    std::vector<OverlayTab> tabs_;
    std::filesystem::path logo_;
    std::string version_;
    std::string title_ = "Options", hint_ = "F1 / L3+R3 close      L1/R1 change tab";
    bool open_ = false;
    int tab_ = 0, row_ = 0;
    int top_ = 0;  // first row shown
    std::string what_;
    std::function<void(SDL_Keycode)> done_;
    std::function<std::optional<OverlayPopup>()> popup_;
    std::function<void()> dismiss_;
};

}  // namespace wargstone::port
