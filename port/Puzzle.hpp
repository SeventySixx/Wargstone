// I giochi senza avversario (cattura, studio di un incantesimo, forgia): la prova di `decomp/` con la sua schermata
// (`cPuzzleMenu`). Scambi, cadute, scintille e cursore sono quelli della battaglia.
#pragma once

#include <deque>
#include <filesystem>
#include <functional>
#include <memory>
#include <string>
#include <vector>

#include "Banner.hpp"
#include "BattleSetup.hpp"
#include "Effects.hpp"
#include "Graphics.hpp"
#include "cGemMovement.hpp"
#include "menus/cPuzzleMenus.hpp"

namespace wargstone::port {

class Puzzle {
public:
    // `finished(riuscito)` arriva quando la prova termina o si abbandona; la schermata è già chiusa.
    using Finished = std::function<void(bool)>;
    static std::unique_ptr<Puzzle> Capture(const std::filesystem::path& data, int hero, const std::string& monster);
    static std::unique_ptr<Puzzle> Study(const std::filesystem::path& data, const SaveHero& hero,
                                         const std::string& spell, unsigned seed);
    static std::unique_ptr<Puzzle> Forge(int hero, const std::u16string& item_name, const std::string& description,
                                         int difficulty, unsigned seed);
    void SetHero(int hero) { hero_index_ = hero; }

    int hero_index() const { return hero_index_; }
    bool capture() const { return capture_ != nullptr; }
    bool forge() const { return forge_ != nullptr; }
    const std::string& code() const { return name_; }  // il mostro della cattura o l'incantesimo studiato
    // La chiave dei testi del gioco: `[X]` è il titolo, `[X_HELP]` l'obiettivo.
    const char* text_key() const { return capture_ ? "CAPTURE" : study_ ? "SPELLGAME" : "ITEMGAME"; }

    // Uno scambio che forma una linea (per le prove senza finestra); falso se non ce n'è.
    bool Suggest(int& x1, int& y1, int& x2, int& y2) const;
    // Effetti e suoni delle animazioni; da chiamare prima di `Menu`.
    void SetUp(const std::filesystem::path& data, std::function<void(const std::string&)> sound);
    // Vero finché ci sono passi da mostrare.
    bool abandoned() const { return abandoned_; }
    void SetAbandoned() { abandoned_ = true; }
    bool Busy() const { return !frames_.empty() || movements_.Busy() || wait_ > 0; }
    void Update(double seconds, const cPuzzleMenu& menu);
    // La schermata, da mettere sulla pila; va chiamata una volta.
    std::unique_ptr<cPuzzleMenu> Menu(Finished finished);
    // Gemme, cursore e obiettivi nel riquadro di `img_grid`.
    void Draw(Graphics& graphics, const SDL_FRect& area, const cPuzzleMenu& menu);
    void DrawBanners(Graphics& graphics) const;  // dopo la schermata
    // Aggiunta del porting: la disposizione 16:9 (WideLayout.hpp).
    void SetWide(bool wide) { wide_ = wide; }
    void DrawBackdrop(Graphics& graphics) const;

private:
    Puzzle() : dice_(1), scripts_(dice_) {}
    const cGridManager& Grid() const;
    struct Frame {
        BoardStep step = BoardStep::Fallen;
        cGridManager grid;
        std::array<int, 5> progress{};  // lo studio
        std::pair<int, int> from, to;   // lo scambio (x 0..7, y 1..8)
        bool refused = false;
        std::vector<BoardNote> notes;
    };
    void Announce(const BoardNote& note);
    const std::vector<BoardNote>& Notes() const;
    void Show(const Frame& frame);
    void CellEffect(const std::string& name, int x, int y);  // x 0..7, y 1..8
    void Sound(const std::string& tag) const {
        if (sound_) sound_(tag);
    }

    struct Floating {
        std::string text, font;
        float x = 0, y = 0;
        double age = 0;
    };
    void Gains(const Frame& frame);  // lo studio: «+N» e scie verso gli obiettivi

    std::vector<Floating> floating_;
    std::vector<Banner> banners_;
    int cascade_ = 0;
    bool ended_ = false;  // la fascia «Game Over» è già partita
    bool abandoned_ = false;
    std::deque<Frame> frames_;
    cGridManager shown_;
    std::array<int, 5> shown_progress_{};
    std::pair<int, int> swap_from_, swap_to_;
    cGemMovementManager movements_;
    std::unique_ptr<Effects> effects_;
    std::unique_ptr<Effects> grid_effects_;  // in 16:9, quelli sul tabellone
    bool wide_ = false;
    SDL_FPoint Placed(float x, float y) const;
    std::function<void(const std::string&)> sound_;
    double clock_ = 0, wait_ = 0, landing_ = 0;
    bool was_selected_ = false;
    int selected_x_ = 0, selected_y_ = 0;

    std::unique_ptr<CapturePuzzle> capture_;
    std::unique_ptr<SpellStudy> study_;
    std::unique_ptr<ForgePuzzle> forge_;
    cDice dice_;
    ScriptHost scripts_;
    SpellTable spells_;
    std::optional<Combatant> hero_;
    int hero_index_ = 0;
    std::string name_;
    std::u16string item_name_;
    std::string description_;
};

}  // namespace wargstone::port
