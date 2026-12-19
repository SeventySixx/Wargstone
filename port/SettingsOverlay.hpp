// Aggiunta del porting: il menu delle opzioni in sovraimpressione (F1), con cornice e caratteri del gioco.
#pragma once

#include <functional>
#include <optional>
#include <string>
#include <utility>
#include <vector>

#include "Graphics.hpp"

namespace wargstone::port {

// Una riga: `value` è il testo a destra (vuoto per un comando), `change` riceve -1 o +1 da sinistra e destra e 0 dal
// tasto di conferma.
struct OverlayRow {
    std::string label;
    std::function<std::string()> value;
    std::function<void(int)> change;
    bool command = false;  // non ha valori da scorrere: niente frecce
};

struct OverlayTab {
    std::string title;
    std::vector<OverlayRow> rows;
};

// Una finestra sopra il menu: un lavoro in corso o un avviso.
struct OverlayPopup {
    std::string title, line, hint;
    std::function<void()> confirm;  // se c'è, è una domanda: il tasto di conferma la esegue
};

class SettingsOverlay {
public:
    void SetTabs(std::vector<OverlayTab> tabs) { tabs_ = std::move(tabs); }
    void SetLogo(std::filesystem::path file) { logo_ = std::move(file); }
    // `popup` dice se c'è una finestra da mostrare; finché c'è, `dismiss` riceve il suo «annulla» o «chiudi».
    void SetPopup(std::function<std::optional<OverlayPopup>()> popup, std::function<void()> dismiss) {
        popup_ = std::move(popup), dismiss_ = std::move(dismiss);
    }
    // Titolo e riga d'aiuto, per un menu diverso dalle opzioni (quello di debug, F12).
    void SetTexts(std::string title, std::string hint) { title_ = std::move(title), hint_ = std::move(hint); }
    bool open() const { return open_; }
    void Toggle();  // mentre aspetta un tasto, F1 annulla solo l'attesa
    // Aspetta il prossimo tasto della tastiera e lo passa a `done`; `what` è il comando da assegnare.
    void Capture(std::string what, std::function<void(SDL_Keycode)> done) {
        what_ = std::move(what), done_ = std::move(done);
    }
    bool capturing() const { return static_cast<bool>(done_); }
    void Captured(SDL_Keycode key) {
        if (done_) std::exchange(done_, {})(key);
    }
    // I tasti coi nomi dei menu del gioco: up, down, left, right, a, b, left_bumper, right_bumper.
    void Key(const std::string& key);
    void Draw(Graphics& graphics) const;

private:
    std::vector<OverlayTab> tabs_;
    std::filesystem::path logo_;
    std::string title_ = "Options", hint_ = "F1 close      L1/R1 change tab";
    bool open_ = false;
    int tab_ = 0, row_ = 0;
    std::string what_;
    std::function<void(SDL_Keycode)> done_;
    std::function<std::optional<OverlayPopup>()> popup_;
    std::function<void()> dismiss_;
};

}  // namespace wargstone::port
