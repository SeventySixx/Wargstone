#include "Puzzle.hpp"

#include "Battle.hpp"

namespace wargstone::port {

std::unique_ptr<Puzzle> Puzzle::Capture(const std::filesystem::path& data, int hero, const std::string& monster) {
    const auto found = LoadMonsterData((data / "pak/Assets/Monsters" / (monster + ".xml")).string());
    if (!found) return nullptr;
    std::unique_ptr<Puzzle> puzzle(new Puzzle);
    puzzle->capture_ = std::make_unique<CapturePuzzle>(*found);
    puzzle->hero_index_ = hero;
    puzzle->name_ = monster;
    return puzzle;
}

std::unique_ptr<Puzzle> Puzzle::Study(const std::filesystem::path& data, const SaveHero& hero, const std::string& spell,
                                      unsigned seed) {
    std::unique_ptr<Puzzle> puzzle(new Puzzle);
    BattleSetup setup(puzzle->scripts_, puzzle->spells_, (data / "pak/Assets").generic_string(),
                      (data / "lua_src/Assets").generic_string());
    if (!setup.Load() ||
        !puzzle->spells_.LoadXmlFile((data / "pak/Assets/Spells" / (spell + ".xml")).generic_string())) {
        return nullptr;
    }
    puzzle->hero_ = setup.Hero(hero.Setup());
    const Spell* wanted = puzzle->spells_.Find(spell);
    if (!puzzle->hero_ || !wanted) return nullptr;
    puzzle->study_ = std::make_unique<SpellStudy>(*puzzle->hero_, StudyTargetsFor(*wanted), seed);
    puzzle->name_ = spell;
    return puzzle;
}

std::unique_ptr<Puzzle> Puzzle::Forge(const std::u16string& item_name, int difficulty, unsigned seed) {
    std::unique_ptr<Puzzle> puzzle(new Puzzle);
    puzzle->forge_ = std::make_unique<ForgePuzzle>(ForgeTarget(difficulty), seed);
    puzzle->item_name_ = item_name;
    return puzzle;
}

std::unique_ptr<cPuzzleMenu> Puzzle::Menu(Finished finished) {
    if (capture_) return std::make_unique<cCaptureMenu>(hero_index_, name_, *capture_, std::move(finished));
    if (study_) return std::make_unique<cSpellGameMenu>(name_, *study_, std::move(finished));
    return std::make_unique<cItemGameMenu>(item_name_, *forge_, std::move(finished));
}

const cGridManager& Puzzle::Grid() const {
    return capture_ ? capture_->grid() : study_ ? study_->grid() : forge_->grid();
}

bool Puzzle::Suggest(int& x1, int& y1, int& x2, int& y2) const {
    const cGridManager& grid = Grid();
    for (y1 = 1; y1 < cGridManager::kRows; ++y1) {
        for (x1 = 0; x1 < cGridManager::kWidth; ++x1) {
            for (const bool across : {true, false}) {
                x2 = x1 + across, y2 = y1 + !across;
                if (x2 < cGridManager::kWidth && y2 < cGridManager::kRows && grid.IsLegalMove(x1, y1, x2, y2)) return true;
            }
        }
    }
    return false;
}

void Puzzle::Draw(Graphics& graphics, const SDL_FRect& area, const cPuzzleMenu& menu) const {
    const cGridManager& grid = Grid();
    for (int x = 0; x < cGridManager::kWidth; ++x) {
        for (int y = 1; y < cGridManager::kRows; ++y) DrawGem(graphics, grid.at(x, y), area.x + x * 50, area.y + (y - 1) * 50);
    }
    const SDL_FRect cell{area.x + (menu.x()) * 50, area.y + (menu.y() - 1) * 50, 50, 50};
    graphics.Frame(cell, menu.selected() ? SDL_Color{120, 220, 255, 255} : SDL_Color{255, 255, 255, 255});
    // [Ipotesi] posizione dei conteggi dello studio: accanto alle gemme obiettivo della schermata.
    if (study_) {
        static const int kRows[5] = {374, 446, 519, 591, 664};
        for (std::size_t i = 0; i < 5; ++i) {
            graphics.Text("font_system",
                          std::to_string(study_->progress()[i]) + "/" + std::to_string(study_->targets()[i]), 806,
                          kRows[i], kTextLeft);
        }
    }
}

}  // namespace wargstone::port
