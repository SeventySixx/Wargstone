// I giochi senza avversario (cattura, studio di un incantesimo, forgia): la prova di `decomp/` con la sua schermata
// (`cPuzzleMenu`). [Pianificato] animazioni delle cadute: il tabellone cambia di colpo.
#pragma once

#include <filesystem>
#include <functional>
#include <memory>
#include <string>

#include "BattleSetup.hpp"
#include "Graphics.hpp"
#include "menus/cPuzzleMenus.hpp"

namespace wargstone::port {

class Puzzle {
public:
    // `finished(riuscito)` arriva quando la prova termina o si abbandona; la schermata è già chiusa.
    using Finished = std::function<void(bool)>;
    static std::unique_ptr<Puzzle> Capture(const std::filesystem::path& data, int hero, const std::string& monster);
    static std::unique_ptr<Puzzle> Study(const std::filesystem::path& data, const SaveHero& hero,
                                         const std::string& spell, unsigned seed);
    static std::unique_ptr<Puzzle> Forge(const std::u16string& item_name, int difficulty, unsigned seed);

    // Uno scambio che forma una linea (per le prove senza finestra); falso se non ce n'è.
    bool Suggest(int& x1, int& y1, int& x2, int& y2) const;
    // La schermata, da mettere sulla pila; va chiamata una volta.
    std::unique_ptr<cPuzzleMenu> Menu(Finished finished);
    // Gemme, cursore e obiettivi nel riquadro di `img_grid`.
    void Draw(Graphics& graphics, const SDL_FRect& area, const cPuzzleMenu& menu) const;

private:
    Puzzle() : dice_(1), scripts_(dice_) {}
    const cGridManager& Grid() const;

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
};

}  // namespace wargstone::port
