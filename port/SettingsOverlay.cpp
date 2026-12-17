#include "SettingsOverlay.hpp"

namespace wargstone::port {

namespace {

constexpr float kTile = 64;
constexpr int kColumns = 13, kLines = 9;  // il riquadro in pezzi della cornice
constexpr float kLeft = (1024 - kColumns * kTile) / 2, kTop = (768 - kLines * kTile) / 2;

}  // namespace

void SettingsOverlay::Toggle() {
    open_ = !open_;
    row_ = 0;
}

void SettingsOverlay::Key(const std::string& key) {
    if (tabs_.empty()) return;
    const int tabs = static_cast<int>(tabs_.size());
    const int rows = static_cast<int>(tabs_[tab_].rows.size());
    if (key == "b") {
        open_ = false;
    } else if (key == "left_bumper" || key == "right_bumper") {
        tab_ = (tab_ + (key == "left_bumper" ? tabs - 1 : 1)) % tabs;
        row_ = 0;
    } else if (rows > 0 && (key == "up" || key == "down")) {
        row_ = (row_ + (key == "up" ? rows - 1 : 1)) % rows;
    } else if (row_ < rows && (key == "left" || key == "right" || key == "a")) {
        tabs_[tab_].rows[row_].change(key == "left" ? -1 : key == "right" ? 1 : 0);
    }
}

void SettingsOverlay::Draw(Graphics& graphics) const {
    if (!open_ || tabs_.empty()) return;
    graphics.Fill({0, 0, 1024, 768}, {0, 0, 0, 150});
    // La cornice delle finestre del gioco: nove pezzi `img_dlg_RC` (riga e colonna: inizio, mezzo, fine).
    for (int line = 0; line < kLines; ++line) {
        for (int column = 0; column < kColumns; ++column) {
            const int r = line == 0 ? 0 : line == kLines - 1 ? 2 : 1;
            const int c = column == 0 ? 0 : column == kColumns - 1 ? 2 : 1;
            graphics.Draw(DrawImage{"img_dlg_" + std::to_string(r) + std::to_string(c),
                                    static_cast<int>(kLeft + column * kTile), static_cast<int>(kTop + line * kTile),
                                    static_cast<int>(kTile), static_cast<int>(kTile)});
        }
    }
    graphics.Text("font_heading", "Opzioni", 512, static_cast<int>(kTop) + 42, kTextCenter);
    constexpr int kTabWidth = 180, kTabHeight = 54;
    const int first = 512 - kTabWidth * static_cast<int>(tabs_.size()) / 2;
    for (int i = 0; i < static_cast<int>(tabs_.size()); ++i) {
        const int x = first + i * kTabWidth, y = static_cast<int>(kTop) + 106;
        graphics.Draw(DrawImage{i == tab_ ? "img_buttsmall_hi" : "img_buttsmall_act", x + 4, y, kTabWidth - 8,
                                kTabHeight});
        graphics.Text(i == tab_ ? "font_button_yellow" : "font_button", tabs_[i].title, x + kTabWidth / 2,
                      y + (i == tab_ ? 9 : 13),
                      kTextCenter);
    }
    const std::vector<OverlayRow>& rows = tabs_[tab_].rows;
    for (int i = 0; i < static_cast<int>(rows.size()); ++i) {
        const int y = static_cast<int>(kTop) + 204 + i * 48;
        const bool chosen = i == row_;
        if (chosen) {
            graphics.Sheet("Assets/Skin/Skin_Battle_Misc.png", {0, 206, 200, 50},
                           {kLeft + 60, static_cast<float>(y) - 6, kColumns * kTile - 120, 40}, false, 0.5f);
        }
        const char* font = chosen ? "font_system_yellow" : "font_system";
        graphics.Text(font, rows[i].label, static_cast<int>(kLeft) + 90, y);
        const std::string value = rows[i].value();
        if (!value.empty()) {
            graphics.Text(font, chosen && !rows[i].command ? "«  " + value + "  »" : value, static_cast<int>(kLeft + kColumns * kTile) - 90,
                          y, kTextRight);
        }
    }
    graphics.Text("font_system", "F1 chiude      L1/R1 (Q/E) cambia scheda", 512,
                  static_cast<int>(kTop + kLines * kTile) - 92, kTextCenter);
}

}  // namespace wargstone::port
