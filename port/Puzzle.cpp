#include "Puzzle.hpp"

#include <SDL3/SDL.h>

#include "Battle.hpp"
#include "WideLayout.hpp"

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

std::unique_ptr<Puzzle> Puzzle::Forge(int hero, const std::u16string& item_name, const std::string& description,
                                      int difficulty, unsigned seed) {
    std::unique_ptr<Puzzle> puzzle(new Puzzle);
    puzzle->forge_ = std::make_unique<ForgePuzzle>(ForgeTarget(difficulty), seed);
    puzzle->item_name_ = item_name;
    puzzle->description_ = description;
    puzzle->hero_index_ = hero;
    return puzzle;
}

void Puzzle::SetUp(const std::filesystem::path& data, std::function<void(const std::string&)> sound) {
    sound_ = std::move(sound);
    effects_ = std::make_unique<Effects>(data);
    grid_effects_ = std::make_unique<Effects>(data);
    shown_ = Grid();
    const auto record = [this](BoardStep step) {
        Frame frame;
        frame.step = step;
        frame.grid = Grid();
        if (study_) frame.progress = study_->progress();
        frame.from = swap_from_;
        frame.to = swap_to_;
        frame.notes = Notes();
        frames_.push_back(std::move(frame));
    };
    if (capture_) capture_->Watch(record);
    else if (study_) study_->Watch(record);
    else forge_->Watch(record);
}

const std::vector<BoardNote>& Puzzle::Notes() const {
    return capture_ ? capture_->notes() : study_ ? study_->notes() : forge_->notes();
}

// [Letto] 0x00116498 e i suoi chiamanti: la fascia (100 punti d'altezza) scorre e svanisce nella seconda metà. Le
// linee lunghe partono 20 punti sopra le gemme e salgono di altri 20 in 2 s; le altre vanno da (512, 384) a (512, 512).
void Puzzle::Announce(const BoardNote& note) {
    switch (note.kind) {
        case BoardNote::Kind::LongLine: {
            const float x = 312 + (static_cast<float>(note.x) + 0.5f) * 50;
            const float y = 196 + (static_cast<float>(note.y) - 0.5f) * 50;
            banners_.push_back({note.length >= 5 ? 200.0f : 100.0f, x, y - 20, x, y - 40, 0, 2});
            Sound("snd_extraturn");
            break;
        }
        case BoardNote::Kind::HeroicEffort:
            banners_.push_back({400, 512, 384, 512, 512, 0, 2});
            Sound("snd_voice_heroiceffort");  // stesso ordine dell'originale (0x001ab828, poi 0x001ab834)
            Sound("snd_heroiceffort");
            break;
        case BoardNote::Kind::Category:
            banners_.push_back({300, 512, 384, 512, 512, 0, 5});
            Sound("snd_spellcategory");
            break;
        case BoardNote::Kind::Hammer:
            banners_.push_back({300, 512, 384, 512, 512, 0, 5});
            Sound("snd_damage");
            break;
    }
}

std::unique_ptr<cPuzzleMenu> Puzzle::Menu(Finished finished) {
    std::unique_ptr<cPuzzleMenu> menu;
    // La schermata dice quali celle sta per scambiare attraverso `play`: qui le si ricorda per l'animazione.
    if (capture_) menu = std::make_unique<cCaptureMenu>(hero_index_, name_, *capture_, std::move(finished));
    else if (study_) menu = std::make_unique<cSpellGameMenu>(name_, *study_, std::move(finished), hero_index_);
    else menu = std::make_unique<cItemGameMenu>(item_name_, *forge_, std::move(finished), description_, hero_index_);
    cPuzzleMenu* screen = menu.get();
    menu->Animate([this] { return Busy(); },
                  [this, screen](int x1, int y1, int x2, int y2) {
                      Frame frame;
                      frame.grid = Grid();
                      frame.progress = shown_progress_;
                      frame.from = {x1, y1};
                      frame.to = {x2, y2};
                      frame.refused = true;
                      frames_.push_back(std::move(frame));
                  });
    return menu;
}

void Puzzle::CellEffect(const std::string& name, int x, int y) {
    (wide_ ? grid_effects_ : effects_)->Start(name, 312 + x * 50 + 25, 196 + (y - 1) * 50 + 25);
}

SDL_FPoint Puzzle::Placed(float x, float y) const { return wide_ ? wide::Place(x, y) : SDL_FPoint{x, y}; }

void Puzzle::DrawBackdrop(Graphics& graphics) const {
    const std::string back = capture_ ? "Assets/Skin/Skin_Backdrop_Capture.png"
                                      : "Assets/Skin/Skin_Backdrop_Minigame.png";
    if (!wide_) return graphics.Cover(back, {0, 0, 1024, 768});
    DrawWideFrame(graphics, back);
    DrawWideGrid(graphics, back);
    const auto piece = [&](SDL_FRect from, SDL_FRect to) {
        graphics.Sheet(back, {from.x / 2, from.y / 2, from.w / 2, from.h / 2}, to);
    };
    // Sopra la griglia: la targa del titolo, o per la cattura lo scudo ai due lati della scritta.
    if (!capture_) return piece({324, 61, 376, 80}, {495, 47, 376, 80});
    for (const float x : {548.0f, 758.0f}) piece({482, 86, 60, 74}, {x, 49, 60, 74});
}

// [Verificato in gioco] nello studio ogni colore abbinato mostra «+N» sulle gemme e manda una scia al suo obiettivo.
// [Ipotesi] nomi e tempi delle scie, presi dalla battaglia (0x001a97a8, 0x001ac2d8).
void Puzzle::Gains(const Frame& frame) {
    static const char* const kFonts[5] = {"font_msg_green", "font_msg_red", "font_msg_yellow", "font_msg_cyan",
                                          "font_msg_white"};
    static const char* const kTrails[5] = {"MessageGreen", "MessageRed", "MessageYellow", "MessageCyan",
                                           "MessageOrange"};
    for (int target = 0; target < 5; ++target) {
        const Gem gem = target == 4 ? Gem::Scroll : static_cast<Gem>(target + 1);
        const int amount = frame.progress[target] - shown_progress_[target];
        float sum_x = 0, sum_y = 0;
        int cells = 0;
        for (int x = 0; x < cGridManager::kWidth; ++x) {
            for (int y = 1; y < cGridManager::kRows; ++y) {
                if (shown_.at(x, y) != gem || frame.grid.at(x, y) == gem) continue;
                const float cx = 312 + (static_cast<float>(x) + 0.5f) * 50, cy = 196 + (static_cast<float>(y) - 0.5f) * 50;
                sum_x += cx, sum_y += cy, ++cells;
                // Il centro del simbolo dell'obiettivo (SpellGameMenu.xml, icon_target0..4).
                if (amount > 0) {
                    const SDL_FPoint to = Placed(763, 386 + 72.0f * static_cast<float>(target));
                    // In 16:9 la scia si ingrandisce col tabellone.
                    const SDL_FPoint end = wide_ ? wide::ToBoard(to) : to;
                    (wide_ ? grid_effects_ : effects_)->Trail(kTrails[target], cx, cy, end.x, end.y, 0.5);
                }
            }
        }
        if (amount > 0 && cells) {
            floating_.push_back({"+" + std::to_string(amount), kFonts[target], sum_x / static_cast<float>(cells),
                                 sum_y / static_cast<float>(cells) - 20, 0});
        }
    }
}

void Puzzle::Show(const Frame& frame) {
    if (frame.refused) {
        // [Letto] 0x001a8dd8: le gemme vanno una verso l'altra e tornano.
        Sound("snd_illegal");
        movements_.AddIllegal(frame.from.first, frame.from.second, frame.to.first, frame.to.second);
        movements_.AddIllegal(frame.to.first, frame.to.second, frame.from.first, frame.from.second);
        return;
    }
    if (frame.step == BoardStep::Swapped) {
        cascade_ = 0;
        // Le celle scambiate sono quelle che differiscono dal tabellone mostrato.
        std::pair<int, int> cells[2];
        int found = 0;
        for (int x = 0; x < cGridManager::kWidth; ++x) {
            for (int y = 1; y < cGridManager::kRows; ++y) {
                if (shown_.at(x, y) != frame.grid.at(x, y) && found < 2) cells[found++] = {x, y};
            }
        }
        if (found == 2) {
            for (const auto& [x, y] : cells) CellEffect("SwapGem", x, y);
            movements_.AddSwap(cells[0].first, cells[0].second, cells[1].first, cells[1].second, true);
            movements_.AddSwap(cells[1].first, cells[1].second, cells[0].first, cells[0].second, false);
            return;  // il tabellone cambia quando lo scambio arriva
        }
    }
    if (frame.step == BoardStep::Cleared) {
        // [Letto] 0x001a97a8: su ogni gemma tolta la scintilla del suo colore. [Verificato in gioco] nella forgia.
        bool heard[7] = {};
        for (int x = 0; x < cGridManager::kWidth; ++x) {
            for (int y = 1; y < cGridManager::kRows; ++y) {
                const Gem gem = shown_.at(x, y);
                if (gem == Gem::Empty || frame.grid.at(x, y) != Gem::Empty) continue;
                static const std::pair<Gem, const char*> kSparks[6] = {
                    {Gem::Earth, "GreenSparkle"}, {Gem::Fire, "RedSparkle"},    {Gem::Air, "YellowSparkle"},
                    {Gem::Water, "CyanSparkle"},  {Gem::Gold, "OrangeSparkle"}, {Gem::Star, "PurpleSparkle"}};
                static const char* const kSounds[6] = {"snd_earth", "snd_fire", "snd_air",
                                                       "snd_water", "snd_gold", "snd_xp"};
                const char* spark = "WhiteSparkle";
                for (std::size_t i = 0; i < 6; ++i) {
                    if (kSparks[i].first != gem) continue;
                    spark = kSparks[i].second;
                    if (!heard[i]) Sound(kSounds[i]), heard[i] = true;
                }
                CellEffect(spark, x, y);
            }
        }
        if (study_) Gains(frame);
        for (const BoardNote& note : frame.notes) Announce(note);
        // [Letto] 0x001ab6d8: dalla seconda cascata un suono per ognuna.
        if (++cascade_ >= 2) Sound("snd_cascade" + std::to_string(std::min(cascade_ - 1, 6)));
        wait_ = 0.3;
    }
    if (frame.step == BoardStep::Fallen) {
        AddFalls(movements_, shown_, frame.grid);
        wait_ = 0.05;
    }
    shown_ = frame.grid;
    shown_progress_ = frame.progress;
}

void Puzzle::Update(double seconds, const cPuzzleMenu& menu) {
    if (!effects_) return;
    clock_ += seconds;
    landing_ -= seconds;
    // [Letto] 0x00112970: l'anello che si allarga quando si sceglie o si lascia una gemma.
    if (menu.selected() != was_selected_) {
        if (menu.selected()) {
            selected_x_ = menu.x(), selected_y_ = menu.y();
            CellEffect("SpellSelectGem0", selected_x_, selected_y_);
        } else if (!Busy()) {
            CellEffect("SpellDeselectGem", selected_x_, selected_y_);
        }
        was_selected_ = menu.selected();
    }
    effects_->Update(seconds);
    grid_effects_->Update(seconds);
    for (Floating& text : floating_) text.age += seconds;
    std::erase_if(floating_, [](const Floating& text) { return text.age > 2.6; });
    UpdateBanners(banners_, seconds);
    for (const GemEvent& event : movements_.Update(static_cast<float>(seconds))) {
        // [Letto] 0x001a73b0: un tonfo a caso, non più di uno ogni 50 ms.
        if (event.kind == GemEventKind::Landed && landing_ <= 0) {
            Sound("snd_stopgem" + std::to_string(SDL_rand(4)));
            landing_ = 0.05;
        }
        if (event.kind == GemEventKind::Swap) shown_.Swap(event.column, event.row, event.other_column, event.other_row);
    }
    if (movements_.Busy()) return;
    if (wait_ > 0) {
        wait_ -= seconds;
        return;
    }
    // Senza più mosse compare «Game Over», poi l'esito ([Ipotesi] l'attesa di 2,5 s).
    const bool lost = study_ ? study_->Over() && !study_->Learned()
                      : forge_ ? forge_->Over() && !forge_->Forged()
                               : capture_->Over() && !capture_->Captured();
    if (frames_.empty() && lost && !ended_ && !capture_) {
        ended_ = true;
        banners_.push_back({0, 512, 384, 512, 512, 0, 5});
        Sound("snd_manadrain");  // [Letto] 0x001a9e78
        wait_ = 2.5;
        return;
    }
    if (!frames_.empty()) {
        const Frame frame = std::move(frames_.front());
        frames_.pop_front();
        Show(frame);
    }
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

void Puzzle::Draw(Graphics& graphics, const SDL_FRect& /*area*/, const cPuzzleMenu& menu) {
    if (wide_) graphics.SetTransform(wide::kScale, wide::kShiftX, wide::kShiftY);
    DrawGems(graphics, shown_, movements_);
    if (!Busy()) DrawRing(graphics, menu.x() + 1, menu.y(), menu.selected(), false, clock_, false, wide_);
    if (wide_ && grid_effects_) grid_effects_->Draw(graphics);
    graphics.SetTransform();
    if (effects_) effects_->Draw(graphics);
    // [Letto] 0x001acd38: il «+N» scende di 80 punti in 2,6 s e svanisce nella seconda metà.
    for (const Floating& text : floating_) {
        const float life = static_cast<float>(text.age / 2.6);
        const SDL_FPoint at = Placed(text.x, text.y);
        const float size = wide_ ? wide::kScale : 1;
        const float fall = 80 * life * size;
        graphics.Text(text.font, text.text, static_cast<int>(at.x), static_cast<int>(at.y + fall), kTextCenter,
                      life > 0.5f ? std::max(0.0f, 2 - 2 * life) : 1.0f, size);
    }
    // [Verificato in gioco] i conteggi, al centro di str_target0..4.
    if (study_) {
        if (wide_) graphics.SetTransform(1, wide::kShift);
        static const int kRows[5] = {374, 446, 518, 590, 662};
        for (std::size_t i = 0; i < 5; ++i) {
            graphics.Text("font_system",
                          std::to_string(shown_progress_[i]) + " / " + std::to_string(study_->targets()[i]), 890, kRows[i],
                          kTextCenter);
            // [Letto] 0x00154a98: l'obiettivo completato ha la spunta (icon_done0..4).
            if (shown_progress_[i] >= study_->targets()[i]) {
                graphics.Draw(DrawImage{"img_button_act", 940, 370 + 72 * static_cast<int>(i), 32, 32});
            }
        }
        graphics.SetTransform();
    }
}

void Puzzle::DrawBanners(Graphics& graphics) const {
    // [Letto] i fogli delle fasce: studio e forgia ne hanno uno proprio.
    const char* sheet = study_ ? "English/Messages_Spell.png" : "English/Messages_Item.png";
    std::vector<Banner> placed = banners_;
    for (Banner& banner : placed) {
        const SDL_FPoint from = Placed(banner.x1, banner.y1), to = Placed(banner.x2, banner.y2);
        banner.x1 = from.x, banner.y1 = from.y, banner.x2 = to.x, banner.y2 = to.y;
    }
    DrawBannerList(graphics, sheet, placed);
}

}  // namespace wargstone::port
