#include "SettingsOverlay.hpp"
#include "Language.hpp"

#include <algorithm>

namespace wargstone::port {

namespace {

constexpr float kTile = 64;
constexpr int kColumns = 13, kLines = 10;  // il riquadro in pezzi della cornice
constexpr int kVisible = 8, kStep = 42;    // le righe che ci stanno; le altre scorrono
// Il riquadro sta più in basso del centro: sopra, fino al bordo dello schermo, c'è il logo.
constexpr float kLeft = (1024 - kColumns * kTile) / 2, kTop = 768 - kLines * kTile - 16;
constexpr float kLogoHeight = 92;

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
    tab_ = 0;  // si parte sempre dalla prima scheda
    row_ = -1;  // dalla barra delle schede
}

void SettingsOverlay::Key(const std::string& key) {
    if (tabs_.empty()) return;
    if (done_) {  // dal pad si può solo rinunciare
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
        // Sopra la prima riga c'è la barra delle schede (-1); da lì in su si torna in fondo.
        row_ = (row_ + 1 + (key == "up" ? rows : 1)) % (rows + 1) - 1;
    } else if (row_ < 0 && (key == "left" || key == "right")) {
        tab_ = (tab_ + (key == "left" ? tabs - 1 : 1)) % tabs;
    } else if (row_ >= 0 && row_ < rows && (key == "left" || key == "right" || key == "a")) {
        tabs_[tab_].rows[row_].change(key == "left" ? -1 : key == "right" ? 1 : 0);
    }
}

namespace {

// La cornice delle finestre del gioco: nove pezzi `img_dlg_RC` (riga e colonna: inizio, mezzo, fine).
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
    graphics.Fill({-256, 0, 1536, 768}, {0, 0, 0, 150});  // anche le fasce del 16:9
    graphics.Draw(DrawImage{"img_mist", 0, 0, 1024, 768});  // la nebbia del gioco, in movimento
    graphics.Logo(logo_, 512, (kTop - kLogoHeight) / 2, kLogoHeight);
    Frame(graphics, kLeft, kTop, kColumns, kLines);
    graphics.Text("font_heading", Tr(title_), 512, static_cast<int>(kTop) + 42, kTextCenter);
    constexpr int kTabWidth = 152, kTabHeight = 54;
    const int first = 512 - kTabWidth * static_cast<int>(tabs_.size()) / 2;
    for (int i = 0; i < static_cast<int>(tabs_.size()); ++i) {
        const int x = first + i * kTabWidth, y = static_cast<int>(kTop) + 106;
        graphics.Draw(DrawImage{i == tab_ ? "img_buttsmall_hi" : "img_buttsmall_act", x + 4, y, kTabWidth - 8,
                                kTabHeight});
        const bool selected = i == tab_ && row_ < 0;  // giallo solo se la scelta è sulla barra
        graphics.Text(selected ? "font_button_yellow" : "font_button", Tr(tabs_[i].title), x + kTabWidth / 2,
                      y + (selected ? 9 : 13),
                      kTextCenter);
    }
    const std::vector<OverlayRow>& rows = tabs_[tab_].rows;
    const int count = static_cast<int>(rows.size());
    const int top = std::clamp(row_ - kVisible + 1, 0, std::max(0, count - kVisible));
    if (count > kVisible && row_ >= 0) {
        graphics.Text("font_system", std::to_string(row_ + 1) + " / " + std::to_string(count), 512,
                      static_cast<int>(kTop) + 172, kTextCenter);
    }
    for (int i = top; i < std::min(count, top + kVisible); ++i) {
        const int y = static_cast<int>(kTop) + 204 + (i - top) * kStep;
        const bool chosen = i == row_;
        if (chosen) {
            graphics.Sheet("Assets/Skin/Skin_Battle_Misc.png", {0, 206, 200, 50},
                           {kLeft + 60, static_cast<float>(y) - 6, kColumns * kTile - 120, 40}, false, 0.5f);
        }
        const char* font = chosen ? "font_system_yellow" : "font_system";
        graphics.Text(font, Tr(rows[i].label), static_cast<int>(kLeft) + 90, y);
        const std::string value = done_ && chosen ? std::string("...") : rows[i].value();
        if (!value.empty()) {
            graphics.Text(font, chosen && !rows[i].command ? "«  " + value + "  »" : value, static_cast<int>(kLeft + kColumns * kTile) - 90,
                          y, kTextRight);
        }
    }
    std::string prompt = Tr("Press the new key for «%»  (Esc cancels)");
    prompt.replace(prompt.find('%'), 1, Tr(what_));
    graphics.Text("font_system",
                  done_ ? prompt : Tr(hint_),
                  512,
                  static_cast<int>(kTop + kLines * kTile) - 92, kTextCenter);
    const std::optional<OverlayPopup> popup = popup_ ? popup_() : std::nullopt;
    if (!popup) return;
    constexpr int kWide = 11, kTall = 5;
    const float px = 512 - kWide * kTile / 2, py = 384 - kTall * kTile / 2;
    graphics.Fill({-256, 0, 1536, 768}, {0, 0, 0, 150});
    Frame(graphics, px, py, kWide, kTall);
    graphics.Text("font_heading", popup->title, 512, static_cast<int>(py) + 44, kTextCenter);
    graphics.Text("font_system_yellow", popup->line, 512, static_cast<int>(py) + 120, kTextCenter);
    graphics.Text("font_system", popup->hint, 512, static_cast<int>(py + kTall * kTile) - 80, kTextCenter);
}

}  // namespace wargstone::port
