#include "SettingsOverlay.hpp"
#include "Language.hpp"

#include <algorithm>

namespace wargstone::port {

namespace {

constexpr float kTile = 64;
constexpr int kColumns = 13, kLines = 10;  // the box in pieces of the frame
constexpr int kVisible = 8, kStep = 42;    // the rows that fit; the others scroll
// The box is lower than the centre: above it, up to the screen edge, there is the logo.
constexpr float kLeft = (1024 - kColumns * kTile) / 2, kTop = 768 - kLines * kTile - 16;
constexpr float kLogoHeight = 92;
constexpr int kTabWidth = 152, kTabHeight = 54, kTabTop = 106, kRowTop = 204;
constexpr float kValueRight = kLeft + kColumns * kTile - 90;
constexpr int kWide = 11, kTall = 5;  // the window above the menu
constexpr float kPopupLeft = 512 - kWide * kTile / 2, kPopupTop = 384 - kTall * kTile / 2;

}  // namespace

void SettingsOverlay::Toggle() {
    if (done_) {
        done_ = {};
        return;
    }
    if (popup_ && popup_()) {
        dismiss_();
        return;
    }
    open_ = !open_;
    tab_ = 0;  // always starts from the first tab
    row_ = -1;  // from the tab bar
    top_ = 0;
}

void SettingsOverlay::Key(const std::string& key) {
    if (tabs_.empty()) return;
    if (done_) {  // from the pad you can only give up
        if (key == "b" || key == "y") done_ = {};
        return;
    }
    if (const std::optional<OverlayPopup> popup = popup_ ? popup_() : std::nullopt) {
        if (key == "a" && popup->confirm) popup->confirm();
        else if (key == "a" || key == "b") dismiss_();
        return;
    }
    const int tabs = static_cast<int>(tabs_.size());
    const int rows = static_cast<int>(tabs_[tab_].rows.size());
    if (key == "b") {
        open_ = false;
    } else if (key == "left_bumper" || key == "right_bumper") {
        tab_ = (tab_ + (key == "left_bumper" ? tabs - 1 : 1)) % tabs;
        if (row_ >= 0) row_ = 0;
    } else if (key == "up" || key == "down") {
        // Above the first row is the tab bar (-1); from there upwards you go back to the bottom.
        row_ = (row_ + 1 + (key == "up" ? rows : 1)) % (rows + 1) - 1;
    } else if (row_ < 0 && (key == "left" || key == "right")) {
        tab_ = (tab_ + (key == "left" ? tabs - 1 : 1)) % tabs;
    } else if (row_ >= 0 && row_ < rows && (key == "left" || key == "right" || key == "a")) {
        tabs_[tab_].rows[row_].change(key == "left" ? -1 : key == "right" ? 1 : 0);
    }
    // With pad and keyboard the chosen row is the last one shown, once past the first page.
    const int shown = static_cast<int>(tabs_[tab_].rows.size());
    top_ = std::clamp(row_ - kVisible + 1, 0, std::max(0, shown - kVisible));
}

void SettingsOverlay::Point(const Graphics& graphics, float x, float y, bool click) {
    if (!open_ || tabs_.empty() || done_) return;  // waiting for a key: the right button gives up
    if (const std::optional<OverlayPopup> popup = popup_ ? popup_() : std::nullopt) {
        // Only the line of the instructions is pressed, so that a stray click neither downloads nor stops a job: in a
        // question its left half is yes, the right one no; elsewhere it closes or cancels.
        const float line = kPopupTop + kTall * kTile - 80;
        const bool on_line = x >= kPopupLeft && x < kPopupLeft + kWide * kTile && y >= line - 8 && y < line + 32;
        if (click && on_line) Key(popup->confirm && x < 512 ? "a" : "b");
        return;
    }
    const int tabs = static_cast<int>(tabs_.size());
    const float first = 512 - kTabWidth * static_cast<float>(tabs) / 2;
    if (y >= kTop + kTabTop && y < kTop + kTabTop + kTabHeight && x >= first && x < first + kTabWidth * tabs) {
        if (click) tab_ = static_cast<int>(x - first) / kTabWidth, row_ = -1, top_ = 0;
        return;
    }
    const std::vector<OverlayRow>& rows = tabs_[tab_].rows;
    const float above = y - (kTop + kRowTop - 6);
    if (x < kLeft + 60 || x >= kLeft + kColumns * kTile - 60 || above < 0) return;
    const int slot = static_cast<int>(above) / kStep;
    const int row = top_ + slot;
    if (slot >= kVisible || row >= static_cast<int>(rows.size())) return;
    row_ = row;
    if (!click) return;
    int direction = 0;
    if (!rows[row].command) {
        const std::string value = rows[row].value();
        if (!value.empty()) {
            const float wide = static_cast<float>(graphics.Width("font_system_yellow", "«  " + value + "  »"));
            if (x >= kValueRight - 30 && x < kValueRight + 16) direction = 1;
            if (x >= kValueRight - wide - 16 && x < kValueRight - wide + 30) direction = -1;
        }
    }
    rows[row].change(direction);
}

void SettingsOverlay::Wheel(int rows) {
    if (!open_ || tabs_.empty() || done_ || (popup_ && popup_())) return;
    const int count = static_cast<int>(tabs_[tab_].rows.size());
    top_ = std::clamp(top_ + rows, 0, std::max(0, count - kVisible));
}

namespace {

// The frame of the game's windows: nine pieces `img_dlg_RC` (row and column: start, middle, end).
void Frame(Graphics& graphics, float left, float top, int columns, int lines) {
    for (int line = 0; line < lines; ++line) {
        for (int column = 0; column < columns; ++column) {
            const int r = line == 0 ? 0 : line == lines - 1 ? 2 : 1;
            const int c = column == 0 ? 0 : column == columns - 1 ? 2 : 1;
            graphics.Draw(DrawImage{"img_dlg_" + std::to_string(r) + std::to_string(c),
                                    static_cast<int>(left + column * kTile), static_cast<int>(top + line * kTile),
                                    static_cast<int>(kTile), static_cast<int>(kTile)});
        }
    }
}

}  // namespace

void SettingsOverlay::Draw(Graphics& graphics) const {
    if (!open_ || tabs_.empty()) return;
    graphics.Fill({-256, 0, 1536, 768}, {0, 0, 0, 150});  // the 16:9 bands too
    graphics.Draw(DrawImage{"img_mist", 0, 0, 1024, 768});  // the game's mist, moving
    graphics.Logo(logo_, 512, (kTop - kLogoHeight) / 2, kLogoHeight);
    Frame(graphics, kLeft, kTop, kColumns, kLines);
    graphics.Text("font_heading", Tr(title_), 512, static_cast<int>(kTop) + 42, kTextCenter);
    const int first = 512 - kTabWidth * static_cast<int>(tabs_.size()) / 2;
    for (int i = 0; i < static_cast<int>(tabs_.size()); ++i) {
        const int x = first + i * kTabWidth, y = static_cast<int>(kTop) + kTabTop;
        graphics.Draw(DrawImage{i == tab_ ? "img_buttsmall_hi" : "img_buttsmall_act", x + 4, y, kTabWidth - 8,
                                kTabHeight});
        const bool selected = i == tab_ && row_ < 0;  // yellow only if the choice is on the bar
        graphics.Text(selected ? "font_button_yellow" : "font_button", Tr(tabs_[i].title), x + kTabWidth / 2,
                      y + (selected ? 9 : 13),
                      kTextCenter);
    }
    const std::vector<OverlayRow>& rows = tabs_[tab_].rows;
    const int count = static_cast<int>(rows.size());
    const int top = std::clamp(top_, 0, std::max(0, count - kVisible));
    if (count > kVisible && row_ >= 0) {
        graphics.Text("font_system", std::to_string(row_ + 1) + " / " + std::to_string(count), 512,
                      static_cast<int>(kTop) + 172, kTextCenter);
    }
    for (int i = top; i < std::min(count, top + kVisible); ++i) {
        const int y = static_cast<int>(kTop) + kRowTop + (i - top) * kStep;
        const bool chosen = i == row_;
        if (chosen) {
            graphics.Sheet("Assets/Skin/Skin_Battle_Misc.png", {0, 206, 200, 50},
                           {kLeft + 60, static_cast<float>(y) - 6, kColumns * kTile - 120, 40}, false, 0.5f);
        }
        const char* font = chosen ? "font_system_yellow" : "font_system";
        graphics.Text(font, Tr(rows[i].label), static_cast<int>(kLeft) + 90, y);
        const std::string value = done_ && chosen ? std::string("...") : rows[i].value();
        if (!value.empty()) {
            graphics.Text(font, chosen && !rows[i].command ? "«  " + value + "  »" : value, static_cast<int>(kValueRight),
                          y, kTextRight);
        }
    }
    std::string prompt = Tr("Press the new key for «%»  (Esc cancels)");
    prompt.replace(prompt.find('%'), 1, Tr(what_));
    graphics.Text("font_system",
                  done_ ? prompt : Tr(hint_),
                  512,
                  static_cast<int>(kTop + kLines * kTile) - 92, kTextCenter);
    // In the bottom right corner of the box, small.
    if (!version_.empty()) {
        graphics.Text("font_system", version_, static_cast<int>(kLeft + kColumns * kTile) - 66,
                      static_cast<int>(kTop + kLines * kTile) - 80, kTextRight, 0.7f, 0.75f);
    }
    const std::optional<OverlayPopup> popup = popup_ ? popup_() : std::nullopt;
    if (!popup) return;
    const float px = kPopupLeft, py = kPopupTop;
    graphics.Fill({-256, 0, 1536, 768}, {0, 0, 0, 150});
    Frame(graphics, px, py, kWide, kTall);
    graphics.Text("font_heading", popup->title, 512, static_cast<int>(py) + 44, kTextCenter);
    graphics.Text("font_system_yellow", popup->line, 512, static_cast<int>(py) + 120, kTextCenter);
    graphics.Text("font_system", popup->hint, 512, static_cast<int>(py + kTall * kTile) - 80, kTextCenter);
}

}  // namespace wargstone::port
