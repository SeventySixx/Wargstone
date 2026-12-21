// Positions and crops carried over from `tools/battle_screen.py`, compared with the game. The times of the pauses
// between steps and the writings of the life changes are ours ([Planned] original effects, particles and messages).
#include "Battle.hpp"

#include <algorithm>
#include <cstdlib>

#include "GameData.hpp"
#include "Lists.hpp"
#include "WideLayout.hpp"

namespace wargstone::port {

namespace {

// [Read] 0x001a8960..0x001a8aa8: crop in Skin_Gems_Grid, drawn side and inset.
bool GemRect(Gem gem, SDL_FRect& source, float& drawn, float& inset) {
    const int value = static_cast<int>(gem);
    drawn = 48;
    inset = 1;
    if (value >= 1 && value <= 7) source = {(value - 1) * 72.f, 0, 71, 71};
    else if (value >= 8 && value <= 14) source = {(value - 8) * 72.f, 72, 71, 71};
    else if (value == 15) source = {0, 288, 100, 100}, drawn = 68, inset = -9;
    else if (value == 16 || value == 17) source = {(value - 16) * 72.f + 72, 216, 71, 71};
    else return false;
    return true;
}

constexpr float kGridX = 312, kGridY = 196, kCell = 50;
const char* const kBattleMisc = "Assets/Skin/Skin_Battle_Misc.png";
const char* const kDialogs = "Assets/Skin/Skin_Dialogs_Character.png";
const char* const kGems = "Assets/Skin/Skin_Gems_Grid.png";

// The centre, on the 16:9 screen, of the symbol next to the gold or experience counter.
SDL_FPoint WideCounter(int side, bool xp) {
    return {side == 0 ? 318.0f : 706 + wide::kShift, xp ? 99.0f : 61.0f};
}

}  // namespace

void DrawGem(Graphics& graphics, Gem gem, float x, float y) {
    SDL_FRect source;
    float drawn, inset;
    if (GemRect(gem, source, drawn, inset)) graphics.Sheet(kGems, source, {x + inset, y + inset, drawn, drawn});
}

void DrawGems(Graphics& graphics, const cGridManager& grid, const cGemMovementManager& movements) {
    for (int x = 0; x < cGridManager::kWidth; ++x) {
        for (int y = 1; y < cGridManager::kRows; ++y) {
            SDL_FRect source;
            float drawn, inset;
            if (!GemRect(grid.at(x, y), source, drawn, inset)) continue;
            const GemOffset offset = movements.Offset(x, y);
            const float left = kGridX + x * kCell + inset + offset.x, top = kGridY + (y - 1) * kCell + inset + offset.y;
            if (top < kGridY - kCell) continue;  // the incoming gems stay above the board
            graphics.Sheet(kGems, source, {left, top, drawn, drawn});
        }
    }
}

void AddFalls(cGemMovementManager& movements, const cGridManager& before, const cGridManager& after) {
    for (int x = 0; x < cGridManager::kWidth; ++x) {
        int source = cGridManager::kRows - 1, incoming = 0;
        for (int y = cGridManager::kRows - 1; y >= 1; --y) {
            if (after.at(x, y) == Gem::Empty) continue;
            while (source >= 1 && before.at(x, source) == Gem::Empty) --source;
            const int from = source >= 1 ? source-- : incoming--;
            if (from != y) movements.AddGravity(x, from, y, SDL_randf());
        }
    }
}

void DrawRing(Graphics& graphics, int x, int y, bool picking, bool waiting, double clock, bool red,
              bool centred) {
    // The game draws the ring 1 point right and below the centre of the cell; in 16:9, where the board is enlarged and
    // the offset is noticeable, it is centred (port).
    const float nudge = centred ? 0.0f : 1.0f;
    const float cx = kGridX + (static_cast<float>(x) - 1) * kCell + nudge,
                cy = kGridY + (static_cast<float>(y) - 1) * kCell + nudge;
    SDL_Color tint{255, 255, 255, 255};
    if (waiting) {
        tint = {128, 128, 128, 102};  // [Read] grey and transparent in the monster's turn
    } else if (picking && red) {
        // Port: on the red ring the three colours would turn it off, only the brightness pulses.
        const auto value = static_cast<Uint8>(200 + 55 * SDL_sin(clock * 8));
        tint = {value, value, value, 255};
    } else if (picking) {
        // [Read] red, green and blue multiplying the ring, bouncing between 50 and 240 every frame ([Hypothesis] 50 per
        // second).
        int values[3] = {145, 60, 230}, steps[3] = {-2, 5, -5};
        for (int frame = static_cast<int>(clock * 50) % 380; frame >= 0; --frame) {
            for (int c = 0; c < 3; ++c) {
                values[c] += steps[c];
                if (values[c] < 50 || values[c] > 240) steps[c] = -steps[c];
            }
        }
        tint = {static_cast<Uint8>(std::clamp(values[0], 0, 255)), static_cast<Uint8>(std::clamp(values[1], 0, 255)),
                static_cast<Uint8>(std::clamp(values[2], 0, 255)), 255};
    }
    graphics.Tinted("bmp_skin_battlemisc", {red ? 92.0f : 220.0f, 74, 128, 128}, {cx - 19, cy - 19, 88, 88}, tint,
                    -clock * (picking ? 120 : 60));
}

Battle::Battle(const MenuGame& game, std::uint32_t seed) : game_(game), dice_(seed + 4), scripts_(dice_) {}

std::unique_ptr<Battle> Battle::Create(const std::filesystem::path& data, const MenuGame& game, const SaveHero& hero,
                                       const std::string& monster, const Opponent& opponent, const std::string& name,
                                       std::uint32_t seed, const SaveHero* handicap, const Lesson* lesson, int first) {
    std::unique_ptr<Battle> battle(new Battle(game, seed));
    const std::filesystem::path assets = data / "pak/Assets";
    BattleSetup setup(battle->scripts_, battle->spells_, assets.generic_string(),
                      (data / "lua_src/Assets").generic_string());
    if (!setup.Load()) return nullptr;
    battle->scripts_.SetTexts(game.texts);
    Battle* self = battle.get();
    battle->scripts_.SetSound([self](const std::string& tag) { self->pending_sounds_.push_back(tag); });
    battle->effects_ = std::make_unique<Effects>(data);
    battle->grid_effects_ = std::make_unique<Effects>(data);
    // [Hypothesis] the points: the centre of the cell or of the portrait.
    battle->scripts_.SetScreenPoints(
        [](int x, int y) {
            return ScriptHost::Point{static_cast<int>(kGridX + (static_cast<float>(x) - 0.5f) * kCell),
                                     static_cast<int>(kGridY + (static_cast<float>(y) - 0.5f) * kCell)};
        },
        [](int index) { return ScriptHost::Point{index == 0 ? 116 : 790, 131}; });
    battle->scripts_.SetLightning([self](ScriptHost::Point from, ScriptHost::Point to, float seconds) {
        self->pending_bolts_.push_back({from, to, seconds});
    });
    battle->scripts_.SetMessage([self](const std::string& text, int target, int colour) {
        static const char* const kFonts[7] = {"font_msg_red",    "font_msg_yellow", "font_msg_green", "font_msg_cyan",
                                              "font_msg_purple", "font_msg_orange", "font_msg_white"};
        // [Hypothesis] at the centre of the board or below the portrait; following lines lower down.
        const float x = target == 0 ? 175.f : target == 1 ? 849.f : 512.f;
        const float y = (target < 0 ? 330.f : 150.f) + 24.f * static_cast<float>(self->pending_messages_.size() % 4);
        SDL_LogDebug(SDL_LOG_CATEGORY_APPLICATION, "message %s", self->game_.Text(text).c_str());
        self->pending_messages_.push_back({self->game_.Text(text), kFonts[std::clamp(colour, 0, 6)], x, y});
    });
    // [Read] an animation on a fighter starts 50 points below the centre of the portrait (0x001bc690), on a cell at its
    // centre (0x001ad8a8); the particles at the centre of both ([Hypothesis] for the cells: 49 points in the original).
    battle->scripts_.SetEffect([self](const std::string& name, int x, int y, bool animated) {
        const std::pair<int, int> at =
            y < 0 ? std::pair<int, int>{x == 0 ? 116 : 790, animated ? 181 : 131}
                  : std::pair<int, int>{static_cast<int>(kGridX + (static_cast<float>(x) - 0.5f) * kCell),
                                        static_cast<int>(kGridY + (static_cast<float>(y) - 0.5f) * kCell)};
        self->pending_effects_.emplace_back(name, at);
    });
    battle->scripts_.SetCompanion([self, &game, assets](const std::string& code) {
        const std::string tag = "[COMP_" + code + "_";
        self->companions_.push_back({game.Text(tag + "NAME]"), game.Text(tag + "DESC]"), game.Text(tag + "ACTV]"),
                                     CompanionPortrait(assets, code)});
    });
    battle->hero_ = setup.Hero(hero.Setup());
    battle->monster_ = opponent(setup);
    if (!battle->hero_ || !battle->monster_) return nullptr;
    if (handicap && !setup.Handicap(*battle->hero_, hero.Setup(), *battle->monster_, handicap->Setup())) return nullptr;
    battle->monster_code_ = monster;
    battle->names_[0] = Utf8(hero.name);
    battle->names_[1] = name.empty() ? game.Text("[MONSTER_" + monster + "_NAME]") : name;
    battle->class_name_ = game.Text("[PROF_" + hero.profession + "_NAME]");
    battle->portraits_[0] = Utf8(hero.portrait);
    battle->portraits_[1] = MonsterPortrait(assets, monster);
    battle->item_icons_ = LoadIcons(assets / "Items");
    battle->effect_icons_ = LoadIcons(assets / "StatusEffects");
    std::error_code error;
    for (const auto& entry : std::filesystem::directory_iterator(assets / "StatusEffects", error)) {
        if (entry.path().extension() != ".xml") continue;
        if (const auto effect = LoadEffectData(entry.path().string())) {
            battle->effect_texts_[effect->code] = {effect->name, effect->description};
        }
    }
    // [Verified in game] the panel shows the hero's gold and experience, not only those just taken.
    battle->hero_->gold = hero.gold;
    battle->hero_->xp = hero.xp;
    battle->start_gold_ = battle->hero_->gold;
    battle->start_xp_ = battle->hero_->xp;
    battle->loop_ = std::make_unique<BattleLoop>(battle->scripts_, battle->spells_, *battle->hero_, *battle->monster_,
                                                 seed, game.difficulty);
    battle->loop_->SetWatcher([self](BattleStep step) { self->Record(step); });
    battle->scripts_.SetItemActivated([self](int side, int slot) { self->pending_items_.emplace_back(side, slot); });
    battle->scripts_.SetGemRewarded([self](int x, int y, const std::array<int, 7>& shown) {
        self->pending_gains_.push_back({{{x, y}}, shown});
    });
    battle->loop_->SetLog([self](const std::string& text) {
        if (text == "Extra turn") self->pending_banner_ = "[EXTRATURN]";
        // [Read] 0x001a9e78 and 0x00113a28.
        if (text.starts_with("No possible move")) self->pending_sounds_.push_back("snd_manadrain");
        if (text == "Spell resisted") {
            self->pending_sounds_.push_back("snd_resistspell");
            self->resisted_frame_ = self->loop_->resisted_element();
        }
    });
    if (lesson) {
        if (battle->scripts_.LoadFile(lesson->script.table, lesson->file)) {
            battle->scripts_.SetTutorialActive(lesson->tutorials);
            battle->scripts_.SetOpenMenu("GameMenu");
            battle->scripts_.SetBattleScript(lesson->script);
        } else {
            SDL_Log("lesson not read: %s", lesson->file.c_str());
        }
    }
    // Before the initial board the fighters are visible.
    self->shown_.fighters[0] = *self->hero_;
    self->shown_.fighters[1] = *self->monster_;
    self->loop_->Start(first);
    // [Verified in game] the game opens with "Starting game..." and the band of who begins ([Read] 0x00166268, types 4
    // and 5; [Hypothesis] the duration of the start).
    self->intro_ = 1.5;
    const bool mine = self->loop_->Current() == 0;
    self->banners_.push_back({300, 512, 384, 512, 512, 0, 2.2, mine ? 0.0f : 244.0f, mine ? 244.0f : 268.0f});
    return battle;
}

void Battle::SetDuel(const SaveHero& other, const std::string& class_name) {
    duel_ = true;
    monster_->gold = other.gold;
    monster_->xp = other.xp;
    shown_.fighters[1].gold = other.gold;
    shown_.fighters[1].xp = other.xp;
    rival_gold_ = monster_->gold;
    rival_xp_ = monster_->xp;
    names_[1] = Utf8(other.name);
    second_class_ = class_name;
    portraits_[1] = Utf8(other.portrait);
}

void Battle::Retranslate(const TextLibrary& before) {
    const auto again = [&](std::string& text) {
        const std::string key = before.KeyOf(text);
        if (!key.empty()) text = game_.Text(key);
    };
    again(title_), again(class_name_), again(second_class_);
    if (!duel_) again(names_[1]);  // in the duel it is the name of a hero
    for (CompanionBanner& banner : companions_) again(banner.name), again(banner.description), again(banner.speech);
}

SpellInput Battle::InputOf(int slot) const {
    const Spell* spell = spells_.Find(Mover().spells.at(static_cast<std::size_t>(slot)));
    return spell ? spell->input : SpellInput::None;
}

bool Battle::Play(const Action& action) {
    last_action_ = action;
    if (action.slot >= 0) {
        const Combatant& caster = loop_->Current() == 0 ? *hero_ : *monster_;
        if (action.slot < static_cast<int>(caster.spells.size())) {
            pending_banner_ = SpellName(caster.spells[static_cast<std::size_t>(action.slot)]);
        }
    }
    const std::size_t errors = scripts_.errors().size();
    const bool played = loop_->Play(action);
    for (std::size_t i = errors; i < scripts_.errors().size(); ++i) {
        SDL_Log("script error: %s", scripts_.errors()[i].c_str());
    }
    return played;
}

void Battle::Record(BattleStep step) {
    Frame frame;
    frame.step = step;
    frame.grid = loop_->grid();
    frame.fighters[0] = *hero_;
    frame.fighters[1] = *monster_;
    frame.current = loop_->turns().order.empty() ? 0 : loop_->Current();  // the board is born before the turns
    frame.action = last_action_;
    frame.banner = pending_banner_;
    pending_banner_.clear();
    frame.sounds = std::move(pending_sounds_);
    pending_sounds_.clear();
    frame.messages = std::move(pending_messages_);
    frame.bolts = std::move(pending_bolts_);
    pending_bolts_.clear();
    pending_messages_.clear();
    if (step == BattleStep::Cleared) frame.gains = loop_->gains();
    frame.destroyed = !pending_gains_.empty();
    frame.gains.insert(frame.gains.end(), pending_gains_.begin(), pending_gains_.end());
    pending_gains_.clear();
    const std::vector<int>& missed = loop_->turns().missed;
    for (std::size_t side = 0; side < 2 && side < missed.size(); ++side) frame.missed[side] = missed[side];
    frame.resisted = resisted_frame_;
    resisted_frame_ = 0;
    frame.items = std::move(pending_items_);
    pending_items_.clear();
    frame.effects = std::move(pending_effects_);
    pending_effects_.clear();
    frames_.push_back(std::move(frame));
}

// The sounds of a step ([Read] the events, docs/public/TECHNICAL_NOTES.md; here derived from the differences).
void Battle::SoundsFor(const Frame& frame) {
    for (const std::string& tag : frame.sounds) Sound(tag);
    // [Read] 0x001acd38 + [Verified in PCSX2, 2026-12-16, 0x001ad1b0]: one sound for every reward of every line (earth,
    // fire, air, water, skulls, gold, experience), together with the "+N"; a line with several rewards or several lines
    // of the same type sound several times (e.g. 4 `snd_water` in an explosion of red skulls).
    static const char* const kRewards[7] = {"snd_earth",  "snd_fire", "snd_air", "snd_water",
                                            "snd_damage", "snd_gold", "snd_xp"};
    if (frame.destroyed || frame.step == BattleStep::Cleared) {
        for (const LineGain& gain : frame.gains) {
            for (std::size_t kind = 0; kind < 7; ++kind) {
                if (gain.shown[kind] > 0) Sound(kRewards[kind]);
            }
        }
    }
    if (frame.step == BattleStep::Cleared) {
        // [Read] 0x001ac2d8: red skulls and wildcards have a sound of their own.
        bool skull = false, wildcard = false;
        for (const LineGain& gain : frame.gains) {
            for (const auto& [x, y] : gain.cells) {
                const Gem gem = shown_.grid.at(x, y);
                skull = skull || gem == Gem::RedSkull;
                wildcard = wildcard || (gem >= Gem::WildcardX2 && gem <= Gem::WildcardX8);
            }
        }
        if (skull) Sound("snd_redskull");
        if (wildcard) Sound("snd_wildcard");
        // [Read] 0x001ab6d8: one sound per cascade from the second; at the fifth the heroic effort.
        if (++cascade_ >= 2) Sound("snd_cascade" + std::to_string(std::min(cascade_ - 1, 6)));
        // [Read] 0x001ac2d8 and 0x001ab6d8: the bands of the lines of 4 and 5 and of the heroic effort.
        for (const LineGain& gain : frame.gains) {
            if (gain.cells.size() < 4) continue;
            // [Read] 0x001ac2d8: every line of 4 or 5 plays `snd_extraturn`, even if the extra turn is already there
            // (the "Extra turn" log appears only the first time and is not enough).
            Sound("snd_extraturn");
            const auto [column, row] = gain.cells[(gain.cells.size() - 1) / 2];
            const float x = 312 + (static_cast<float>(column) + 0.5f) * 50;
            const float y = 196 + (static_cast<float>(row) - 0.5f) * 50;
            banners_.push_back({gain.cells.size() >= 5 ? 200.0f : 100.0f, x, y - 20, x, y - 40});
        }
        if (cascade_ == 5) banners_.push_back({400, 512, 384, 512, 512});
        if (cascade_ == 5 && (frame.current == 0 || duel_)) {
            // [Verified in PCSX2, 2026-12-16] order of the original: voice (0x001ab828), then effect (0x001ab834)
            Sound("snd_voice_heroiceffort");
            Sound("snd_heroiceffort");
        }
    }
    if (frame.step == BattleStep::Swapped || frame.step == BattleStep::Cast || frame.step == BattleStep::Settled) {
        cascade_ = 0;
    }
    // [Read] 0x00186e48: once per battle, with the hero between 1 and 10 life points.
    const int life = frame.fighters[0].life;
    if (!near_death_ && life >= 1 && life <= 10) {
        near_death_ = true;
        Sound("snd_voice_neardeath");
    }
    if (frame.banner == "[EXTRATURN]") Sound("snd_extraturn");
    if (frame.step == BattleStep::Cast && frame.current == 1) Sound("snd_aispell");
    if (frame.step == BattleStep::Settled && frame.current != turn_owner_) {
        if (turn_owner_ >= 0) {
            Sound(frame.current == 0 ? "snd_newturn" : "snd_enemyturn");
            StartEffect("NewTurn", frame.current == 0 ? 459 : 572, 121);  // [Read] 0x00114000
        }
        turn_owner_ = frame.current;
    }
}

// [Read] 0x001a97a8: for every matched gem the <Colour>Sparkle particle and a half-second trail towards the bar of its
// colour, the gold or the experience of the mover; from the skulls a bolt goes towards the opposing portrait. Arrivals
// of 0x001152d0, from the corner of icon_gamechar0/1. [Hypothesis] the white spark of the skulls.
void Battle::SparkCleared(const Frame& frame) {
    const int side = frame.current == 1 ? 1 : 0;
    const float panel = side == 0 ? 50.0f : 724.0f, top = 50.0f;
    const float numbers = panel + (side == 0 ? 268.0f : -18.0f);
    for (int x = 0; x < cGridManager::kWidth; ++x) {
        for (int y = 1; y < cGridManager::kRows; ++y) {
            const Gem gem = shown_.grid.at(x, y);
            if (gem == Gem::Empty || frame.grid.at(x, y) != Gem::Empty) continue;
            const float cx = kGridX + (static_cast<float>(x) + 0.5f) * kCell;
            const float cy = kGridY + (static_cast<float>(y) - 0.5f) * kCell;
            const int ix = static_cast<int>(cx), iy = static_cast<int>(cy);
            const auto go = [&](const char* sparkle, const char* trail, float tx, float ty) {
                StartEffect(sparkle, ix, iy);
                Trail(trail, cx, cy, tx, ty, 0.5);
            };
            const auto bar = [&](float offset, const char* sparkle, const char* trail) {
                go(sparkle, trail, panel + offset, top + 106);
            };
            // In 16:9 the gold and experience counters are elsewhere: the trail reaches their symbol.
            const auto counter = [&](const char* sparkle, const char* trail, bool xp) {
                if (!wide_) return go(sparkle, trail, numbers, top + (xp ? 120 : 94));
                StartEffect(sparkle, ix, iy);
                const SDL_FPoint to = wide::ToBoard(WideCounter(side, xp));
                grid_effects_->Trail(trail, cx, cy, to.x, to.y, 0.5);
            };
            switch (gem) {
                case Gem::Earth: bar(142, "GreenSparkle", "MessageGreen"); break;
                case Gem::Fire: bar(172, "RedSparkle", "MessageRed"); break;
                case Gem::Air: bar(202, "YellowSparkle", "MessageYellow"); break;
                case Gem::Water: bar(232, "CyanSparkle", "MessageCyan"); break;
                case Gem::Gold: counter("OrangeSparkle", "MessageOrange", false); break;
                case Gem::Star: counter("PurpleSparkle", "MessagePurple", true); break;
                case Gem::Skull:
                case Gem::RedSkull:
                    StartEffect("WhiteSparkle", ix, iy);
                    Lightning(ix, iy, (side == 0 ? 724 : 50) + 61, static_cast<int>(top) + 80, 0.5f);
                    break;
                default: StartEffect("WhiteSparkle", ix, iy); break;
            }
        }
    }
}

// [Read] 0x001ac2d8 and 0x001acd38: for every line a "+N" per reward, in the colour of the entry, from the centre of
// the gems (20 points above, each 32 higher than the previous); it goes down 80 points in 2.6 s and fades in the second
// half.
void Battle::RewardTexts(const Frame& frame) {
    static const std::pair<int, const char*> kOrder[7] = {
        {0, "font_msg_green"}, {1, "font_msg_red"},    {2, "font_msg_yellow"}, {3, "font_msg_cyan"},
        {5, "font_msg_orange"}, {6, "font_msg_purple"}, {4, "font_msg_white"}};
    for (const LineGain& gain : frame.gains) {
        if (gain.cells.empty()) continue;
        float x = 0, y = 0;
        for (const auto& [column, row] : gain.cells) {
            x += kGridX + (static_cast<float>(column) + 0.5f) * kCell;
            y += kGridY + (static_cast<float>(row) - 0.5f) * kCell;
        }
        x /= static_cast<float>(gain.cells.size());
        y = y / static_cast<float>(gain.cells.size()) - 20;
        for (const auto& [kind, font] : kOrder) {
            const int value = gain.shown[static_cast<std::size_t>(kind)];
            if (value <= 0) continue;
            floating_.push_back({"+" + std::to_string(value), font, x, y, 0, 80 / 2.6f, 2.6, true});
            y -= 32;
        }
        // [Read] 0x001acd38: "Wildcard!" rises from 32 to 80 points above the centre, in the colour of the line.
        if (gain.wildcard) {
            const char* font = "font_msg_white";
            for (const auto& [kind, colour] : kOrder) {
                if (gain.shown[static_cast<std::size_t>(kind)] > 0) {
                    font = colour;
                    break;
                }
            }
            const float centre = 196 + (static_cast<float>(gain.cells[gain.cells.size() / 2].second) - 0.5f) * 50;
            floating_.push_back({game_.Text("[WILDCARD]"), font, x, centre - 32, 0, -48 / 2.6f, 2.6, true});
        }
    }
}

void Battle::CellEffect(const std::string& name, int x, int y) {
    StartEffect(name, static_cast<int>(kGridX + (static_cast<float>(x) - 0.5f) * kCell),
                    static_cast<int>(kGridY + (static_cast<float>(y) - 0.5f) * kCell));
}

// [Read] 0x001aa1d8: the two cells the monster is about to swap, with the red ring.
void Battle::ShowEnemyMove(const Action& action) {
    CellEffect("MoveGemAI_0", action.x1, action.y1);
    CellEffect("MoveGemAI_1", action.x2, action.y2);
}

// Moves to the frame: starts the movements between the board shown and the new one, and the writings of the changes.
void Battle::Show(const Frame& frame) {
    SoundsFor(frame);
    // [Read] 0x001a9e78: with no moves, the "Mana Drain" band for 5 s.
    if (std::find(frame.sounds.begin(), frame.sounds.end(), "snd_manadrain") != frame.sounds.end()) {
        banners_.push_back({0, 512, 384, 512, 512, 0, 5});
    }
    ShowItems(frame);
    floating_.insert(floating_.end(), frame.messages.begin(), frame.messages.end());
    for (const auto& bolt : frame.bolts) {
        Lightning(bolt.from.first, bolt.from.second, bolt.to.first, bolt.to.second, bolt.seconds);
    }
    for (const auto& [name, at] : frame.effects) StartEffect(name, at.first, at.second);
    if (frame.step == BattleStep::Cleared || frame.destroyed) SparkCleared(frame);
    RewardTexts(frame);
    for (int side = 0; side < 2; ++side) {
        const int change = frame.fighters[side].life - shown_.fighters[side].life;
        // With the invalid move the damage appears on the board (below).
        if (change != 0 && !(frame.step == BattleStep::Refused && side == (frame.current == 1))) {
            floating_.push_back({(change > 0 ? "+" : "") + std::to_string(change),
                                 change > 0 ? "font_msg_green" : "font_msg_red", side == 0 ? 175.f : 849.f, 110});
        }
    }
    if (!frame.banner.empty()) {
        banner_ = frame.banner == "[EXTRATURN]" ? game_.Text("[EXTRATURN]") : frame.banner;
        banner_time_ = 1.4;
    }
    if (frame.step == BattleStep::Swapped) {
        const Action& a = frame.action;
        // [Read] 0x001a8dd8: at every valid swap a ring widens over the two gems, green, or red for the monster. Port:
        // the second player of the duel also has the red ring.
        const char* ring = frame.current != 1 ? "SwapGem" : duel_ ? "SwapGemP2" : "SwapGemAI";
        CellEffect(ring, a.x1, a.y1);
        CellEffect(ring, a.x2, a.y2);
        movements_.AddSwap(a.x1 - 1, a.y1, a.x2 - 1, a.y2, true);
        movements_.AddSwap(a.x2 - 1, a.y2, a.x1 - 1, a.y1, false);
        return;  // the board changes when the swap arrives
    }
    if (frame.step == BattleStep::Refused) {
        const Action& a = frame.action;
        // [Read] 0x001a8dd8: the gems go towards each other and return, with `snd_illegal`.
        Sound("snd_illegal");
        const int mover = frame.current == 1 ? 1 : 0;
        const int damage = shown_.fighters[mover].life - frame.fighters[mover].life;
        if (damage > 0) Sound("snd_damage");
        // [Verified in game] "Illegal move" and the damage, from the first gem of the swap: the writing rises 20 points
        // from 20 above, the number goes down 80, in 2.6 s.
        const float x = kGridX + (static_cast<float>(a.x1) - 0.5f) * kCell;
        const float y = kGridY + (static_cast<float>(a.y1) - 0.5f) * kCell;
        floating_.push_back({game_.Text("[ILLEGALMOVE]"), "font_msg_white", x, y - 20, 0, -20 / 2.6f, 2.6, true});
        if (damage > 0) floating_.push_back({"-" + std::to_string(damage), "font_msg_white", x, y, 0, 80 / 2.6f, 2.6, true});
        movements_.AddIllegal(a.x1 - 1, a.y1, a.x2 - 1, a.y2);
        movements_.AddIllegal(a.x2 - 1, a.y2, a.x1 - 1, a.y1);
    }
    if (frame.resisted > 0) resisted_.push_back({frame.resisted, frame.current == 1 ? 1 : 0});
    if (frame.step == BattleStep::Fallen) AddFalls(movements_, shown_.grid, frame.grid);
    if (frame.step == BattleStep::Drained) {
        // [Read] 0x001a9e78: the gems fly away downwards; the new board arrives after 3 s and enters from the top.
        const cGridManager falling = shown_.grid;
        for (int x = 0; x < cGridManager::kWidth; ++x) {
            for (int y = 1; y < cGridManager::kRows; ++y) {
                if (falling.at(x, y) == Gem::Empty) continue;
                movements_.AddManaDrain(x, y, SDL_randf(), SDL_rand(9) - 4, SDL_rand(9) - 2);  // [Read] 0x001a7980
            }
        }
        shown_ = frame;
        shown_.grid = falling;  // each cell empties when its gem has gone out
        wait_ = 1.2;            // with the fall, about 3 s
        return;
    }
    shown_ = frame;
    wait_ = frame.step == BattleStep::Cleared ? 0.3 : frame.step == BattleStep::Cast ? 0.9 : 0.05;
}

// [Read] 0x00114688: on the item's icon the ItemSparkle particle, which slides up to 80 points to the right in 1 s.
void Battle::ShowItems(const Frame& frame) {
    for (const auto& [side, slot] : frame.items) {
        // [Read] 0x001147b8..0x001147e4 + [Verified in PCSX2, 2026-12-16]: the sound, with a 500 ms threshold.
        if (const Uint64 now = SDL_GetTicks(); now >= item_sound_until_) {
            Sound("snd_useitem");
            item_sound_until_ = now + 500;
        }
        const float x = (side == 0 ? 120.0f : 794.0f) + 62.0f * static_cast<float>(slot % 2);
        const float y = 227.0f + 62.0f * static_cast<float>(slot / 2);
        StartEffect("ItemSparkle", static_cast<int>(x) + 10, static_cast<int>(y));
        Trail("ItemSparkle", x + 10, y, x + 80, y, 1.0);
    }
}

void Battle::DrawBanners(Graphics& graphics) const {
    std::vector<Banner> placed = banners_;
    for (Banner& banner : placed) {
        const SDL_FPoint from = Placed(banner.x1, banner.y1), to = Placed(banner.x2, banner.y2);
        banner.x1 = from.x, banner.y1 = from.y, banner.x2 = to.x, banner.y2 = to.y;
    }
    DrawBannerList(graphics, "English/Messages.png", placed);
}

SDL_FPoint Battle::Placed(float x, float y) const { return wide_ ? wide::Place(x, y) : SDL_FPoint{x, y}; }

void Battle::StartEffect(const std::string& name, int x, int y) {
    if (wide_ && wide::InGrid(static_cast<float>(x), static_cast<float>(y))) return grid_effects_->Start(name, x, y);
    // The flash of the new turn follows the marker.
    if (wide_ && name == "NewTurn") return effects_->Start(name, x < 512 ? 355 : 1015, 183);
    const SDL_FPoint at = Placed(static_cast<float>(x), static_cast<float>(y));
    effects_->Start(name, static_cast<int>(at.x), static_cast<int>(at.y));
}

// In 16:9 lightning bolts and trails that touch the board are enlarged with it.
void Battle::Lightning(int x1, int y1, int x2, int y2, float seconds) {
    if (wide_ && (wide::InGrid(static_cast<float>(x1), static_cast<float>(y1)) ||
                  wide::InGrid(static_cast<float>(x2), static_cast<float>(y2)))) {
        const SDL_FPoint a = wide::ToBoard(Placed(static_cast<float>(x1), static_cast<float>(y1)));
        const SDL_FPoint b = wide::ToBoard(Placed(static_cast<float>(x2), static_cast<float>(y2)));
        return grid_effects_->Lightning(static_cast<int>(a.x), static_cast<int>(a.y), static_cast<int>(b.x),
                                        static_cast<int>(b.y), seconds);
    }
    const SDL_FPoint from = Placed(static_cast<float>(x1), static_cast<float>(y1));
    const SDL_FPoint to = Placed(static_cast<float>(x2), static_cast<float>(y2));
    effects_->Lightning(static_cast<int>(from.x), static_cast<int>(from.y), static_cast<int>(to.x),
                        static_cast<int>(to.y), seconds);
}

void Battle::Trail(const std::string& name, float x1, float y1, float x2, float y2, double seconds) {
    if (wide_ && (wide::InGrid(x1, y1) || wide::InGrid(x2, y2))) {
        const SDL_FPoint a = wide::ToBoard(Placed(x1, y1)), b = wide::ToBoard(Placed(x2, y2));
        return grid_effects_->Trail(name, a.x, a.y, b.x, b.y, seconds);
    }
    const SDL_FPoint from = Placed(x1, y1), to = Placed(x2, y2);
    effects_->Trail(name, from.x, from.y, to.x, to.y, seconds);
}

// In 16:9 the grid is an enlarged box of the original background.
void DrawWideGrid(Graphics& graphics, const std::string& back) {
    constexpr float kMargin = 6;
    graphics.Sheet(back, {(312 - kMargin) / 2, (196 - kMargin) / 2, (400 + 2 * kMargin) / 2, (400 + 2 * kMargin) / 2},
                   {wide::kGridX - kMargin * wide::kScale, wide::kGridY - kMargin * wide::kScale,
                    wide::kGridSide + 2 * kMargin * wide::kScale, wide::kGridSide + 2 * kMargin * wide::kScale});
}

// The wide background composed with pieces of the original ones (half-size images): the two whole sides of `sides` at
// the edges, in the centre a band of the battle without grid repeated mirrored.
void DrawWideFrame(Graphics& graphics, const std::string& sides) {
    const std::string back = "Assets/Skin/Skin_Backdrop_Battle.png";
    // `from` in points of the 4:3 screen, `flip`: 1 = mirrored, 2 = upside down.
    const auto piece = [&graphics](const std::string& image, SDL_FRect from, SDL_FRect to, int flip = 0) {
        graphics.Sheet(image, {from.x / 2, from.y / 2, from.w / 2, from.h / 2}, to, (flip & 1) != (flip >> 1), 1,
                       flip & 2 ? 180 : 0);
    };
    // Repeats `tile` mirrored between columns 302 and 1064, starting from height `top`.
    const auto row = [&](SDL_FRect tile, float top, int flip) {
        for (int i = 0; 302 + tile.w * static_cast<float>(i) < 1064; ++i) {
            const float left = 302 + tile.w * static_cast<float>(i);
            const float width = std::min(tile.w, 1064 - left);
            const bool mirrored = i % 2 != 0;
            piece(back, {mirrored ? tile.x + tile.w - width : tile.x, tile.y, width, tile.h},
                  {left, top, width, tile.h}, flip | (mirrored ? 1 : 0));
        }
    };
    for (int i = 0; i * 70 < 768; ++i) row({308, 632, 408, 70}, 70.0f * static_cast<float>(i), i % 2 ? 2 : 0);
    row({330, 0, 364, 46}, 0, 0);
    row({330, 728, 364, 40}, 728, 0);
    piece(sides, {0, 0, 303, 768}, {0, 0, 303, 768});
    piece(sides, {721, 0, 303, 768}, {wide::kWidth - 303, 0, 303, 768});
    // The red band at the top and bottom is a gradient: it is stretched whole, between the side borders, without seams.
    for (const auto& [top, height] : {std::pair{0.0f, 20.0f}, std::pair{732.0f, 36.0f}}) {
        piece(back, {36, top, 952, height}, {36, top, wide::kWidth - 72, height});
    }
}

void Battle::DrawWideBackdrop(Graphics& graphics) const {
    const std::string back = "Assets/Skin/Skin_Backdrop_Battle.png";
    DrawWideFrame(graphics, back);
    DrawWideGrid(graphics, back);
    const auto piece = [&](SDL_FRect from, SDL_FRect to) {
        graphics.Sheet(back, {from.x / 2, from.y / 2, from.w / 2, from.h / 2}, to);
    };
    // In place of the symbols drawn in the background, the game's gems made smaller (cropped to the visible part).
    const auto gem = [&](SDL_FRect source, float cx, float cy, float size) {
        const float scale = size / std::max(source.w, source.h);
        graphics.Sheet(kGems, source, {cx - source.w * scale / 2, cy - source.h * scale / 2, source.w * scale,
                                       source.h * scale});
    };
    for (const float base : {194.0f, 868 + wide::kShift}) {  // below the mana bars
        for (int n = 0; n < 4; ++n) {
            const float cx = base + 30.0f * static_cast<float>(n);
            const float original = base > 512 ? cx - wide::kShift : cx;
            piece({original + 14, 146, 1, 23}, {cx - 14, 146, 28, 23});
            gem({72.0f * static_cast<float>(n), 2, 71, 66}, cx, 162, 24);
        }
    }
    for (int side = 0; side < 2; ++side) {  // gold and experience
        const SDL_FPoint gold = WideCounter(side, false), xp = WideCounter(side, true);
        gem({436, 2, 65, 66}, gold.x, gold.y, 30);
        gem({363, 2, 64, 64}, xp.x, xp.y, 30);
    }
}

bool Battle::CountDown(double seconds) {
    if (turn_seconds_ <= 0) return false;
    // During the animations and the monster's turn the count is stopped, and starts over at the next turn.
    if (Busy() || loop_->Over() || (loop_->Current() != 0 && !duel_)) {
        time_left_ = turn_seconds_;
        return false;
    }
    const int before = static_cast<int>(time_left_);
    time_left_ -= seconds;
    if (time_left_ > 0) {
        // [Read] cGameMenu::vf03: a tick at every second that passes.
        if (static_cast<int>(time_left_) != before) Sound("snd_tick");
        return false;
    }
    Sound("snd_damage");  // [Read] 0x00110060
    Sound("snd_forceendturn");
    time_left_ = turn_seconds_;
    last_action_ = {};
    loop_->Pass();
    return true;
}

void Battle::Update(double seconds) {
    clock_ += seconds;
    // [Read] 0x00107c00: banner number i appears after 500 + 2000 i ms, with its sound.
    const double before = companion_time_;
    companion_time_ += seconds;
    for (std::size_t i = 0; i < companions_.size(); ++i) {
        const double start = 0.5 + 2.0 * static_cast<double>(i);
        if (before < start && companion_time_ >= start) Sound("snd_activatecompanion");
    }
    effects_->Update(seconds);
    grid_effects_->Update(seconds);
    UpdateBanners(banners_, seconds);
    for (Resisted& entry : resisted_) entry.age += seconds;
    std::erase_if(resisted_, [](const Resisted& entry) { return entry.age >= 2; });
    intro_ = std::max(0.0, intro_ - seconds);
    // [Verified in game] the life bars fill up ([Hypothesis] the pace: at least 60 points per second).
    for (int side = 0; side < 2; ++side) {
        const Combatant& c = shown_.fighters[side];
        const double step = std::max(60, c.max_life) * seconds, target = std::max(c.life, 0);
        shown_life_[side] += std::clamp(target - shown_life_[side], -step, step);
    }
    banner_time_ = std::max(0.0, banner_time_ - seconds);
    for (Floating& text : floating_) text.age += seconds;
    std::erase_if(floating_, [](const Floating& text) { return text.age > text.life; });
    landing_ -= seconds;
    for (const GemEvent& event : movements_.Update(static_cast<float>(seconds))) {
        // [Read] 0x001a73b0: a random thud, no more than one every 50 ms.
        if (event.kind == GemEventKind::Landed && landing_ <= 0) {
            Sound("snd_stopgem" + std::to_string(SDL_rand(4)));
            landing_ = 0.05;
        }
        if (event.kind == GemEventKind::Drain) shown_.grid.set(event.column, event.row, Gem::Empty);
        if (event.kind == GemEventKind::Swap) {
            shown_.grid.Swap(event.column, event.row, event.other_column, event.other_row);
        }
    }
    if (movements_.Busy()) return;
    if (wait_ > 0) {
        wait_ -= seconds;
        return;
    }
    if (!frames_.empty()) {
        const Frame frame = std::move(frames_.front());
        frames_.pop_front();
        Show(frame);
    }
}

// [Read] 0x001a2a28.
void Battle::DrawPanel(Graphics& graphics, int side) {
    const Combatant& c = shown_.fighters[side];
    const float x = side == 0 ? 50 : 724, y = 50;
    const float tx = side == 0 ? x + 255 : x - 8;
    const int align = side == 0 ? kTextLeft : kTextRight;
    const auto text = [&graphics](const std::string& value, float left, float top, int flags = kTextCenter,
                                  const std::string& font = "font_small") {
        graphics.Text(font, value, static_cast<int>(left), static_cast<int>(top), flags);
    };
    const auto level = [this](int value) {
        return game_.texts ? game_.texts->FormatInt("[LEVEL_N]", value) : std::to_string(value);
    };
    // In 16:9 name and level sit at the edges of the grid, without the class.
    if (wide_) graphics.SetTransform(1, side == 0 ? 0 : wide::kShift);
    const float name_x = !wide_ ? tx : side == 0 ? wide::kGridX - 2 : 959 - wide::kShift;
    text(names_[side], name_x, y - 3, align, "font_system");
    const std::string& class_name = side == 0 || !wide_ ? (side == 0 ? class_name_ : second_class_) : std::string();
    const bool with_class = !wide_ && !class_name.empty();
    if (with_class) text(class_name, tx, y + 30, align);
    text(level(c.level), name_x, y + (with_class ? 55 : 35), align);
    if (!portraits_[side].empty()) {
        graphics.Sheet(portraits_[side], {0, 0, 256, 256}, {x + 6, y + 21, 120, 120}, side == 1);
    }

    int shown = 0;
    for (const ActiveEffect& effect : c.effects) {
        const auto icon = effect_icons_.find(effect.code);
        if (icon == effect_icons_.end() || shown >= 16) continue;
        graphics.Sheet("Assets/Graphics/StatusEffects.png",
                       {icon->second % 16 * 16.f, icon->second / 16 * 16.f, 16, 16},
                       {x + 9 + shown % 4 * 26, y + 115 - shown / 4 * 26, 20, 20});
        ++shown;
    }

    const int max_life = std::max(c.max_life, 1);
    const int life = std::clamp(static_cast<int>(shown_life_[side] + 0.5), 0, max_life);
    graphics.Sheet(kBattleMisc, {0, 59, static_cast<float>(life * 172 / max_life), 15},
                   {x + 5, y, static_cast<float>(life * 242 / max_life), 19});
    std::string bar = game_.Text("[LIFE_BAR_TEXT]");  // "%d of %d" in the game's language
    for (const int value : {life, c.max_life}) {
        if (const std::size_t at = bar.find("%d"); at != std::string::npos) bar.replace(at, 2, std::to_string(value));
    }
    text(bar, x + 127, y - 4);

    // Four mana columns: capacity and content, scaled on the highest capacity.
    const int top = std::max(1, *std::max_element(c.max_mana.begin(), c.max_mana.end()));
    for (int k = 0; k < 4; ++k) {
        const auto element = static_cast<std::size_t>(k);
        for (const auto& [source, amount] :
             {std::pair{k * 21, c.max_mana[element]}, std::pair{84 + k * 21, c.mana[element]}}) {
            const int height = std::min(amount, top) * 76 / top;
            graphics.Sheet(kBattleMisc, {static_cast<float>(source), 0, 14, 58},
                           {x + 133 + 30 * k, y + 97 - height, 22, static_cast<float>(height)});
        }
        text(std::to_string(c.mana[element]), x + 144 + 30 * k, y + 120);
    }

    const float nx = side == 0 ? x + 285 : x - 38;
    text(std::to_string(c.gold), nx, wide_ ? y - 3 : y + 79, align, "font_gold");
    text(std::to_string(c.xp), nx, wide_ ? y + 35 : y + 108, align, "font_xp");

    for (int slot = 0; slot < 4; ++slot) {
        const auto icon = item_icons_.find(c.items[static_cast<std::size_t>(slot)]);
        if (icon == item_icons_.end()) continue;
        graphics.Sheet("Assets/Graphics/Items.png", {icon->second % 10 * 50.f, icon->second / 10 * 50.f, 50, 50},
                       {x + 70 + slot % 2 * 62, y + 153 + slot / 2 * 62, 48, 48});
    }

    for (int k = 0; k < 4; ++k) {
        graphics.Sheet(kDialogs, {276 + 35.f * k, 193, 34, 36}, {x + 11 + 60 * k, y + 279, 50, 40});
        text(std::to_string(std::clamp(c.spell_resistance[static_cast<std::size_t>(k)], 0, 100)) + "%",
             x + 36 + 60 * k, y + 284);
    }

    for (std::size_t slot = 0; slot < c.spells.size() && slot < 7; ++slot) {
        const Spell* spell = spells_.Find(c.spells[slot]);
        if (!spell) continue;
        const std::array<int, 4> cost = SpellCost(c, *spell);
        const float row_x = x + 12, row_y = y + 322 + 50 * static_cast<float>(slot);
        const int left = slot < c.spell_cooldown.size() ? c.spell_cooldown[slot] : 0;
        const bool ready = (side == 0 || duel_) && shown_.current == side && left <= 0 && CanPay(c, cost);
        graphics.Sheet(kDialogs, {95, ready ? 302.f : 378.f, 178, 37}, {row_x, row_y, 228, 42}, false,
                       left > 0 ? 0.25f : 1);
        // [Verified in game] the chosen row is lit as in the lists.
        if (selected_side_ == side && selected_slot_ == static_cast<int>(slot)) {
            graphics.Sheet(kBattleMisc, {0, 206, 200, 50}, {row_x - 4, row_y, 236, 42});
        }
        text(SpellName(spell->code), x + 126, row_y - 4, kTextCenter, "font_system");
        for (int element = 0; element < 4; ++element) {
            if (cost[static_cast<std::size_t>(element)] <= 0) continue;
            graphics.Sheet(kDialogs, {494, 193 + 19.f * element, 18, 18},
                           {x + 21 + 55 * element, row_y + 25, 16, 14});
            text(std::to_string(cost[static_cast<std::size_t>(element)]), x + 41 + 55 * element, row_y + 18, kTextLeft);
        }
        if (left > 0) {
            graphics.Sheet("Assets/Graphics/Hourglass.png", {0, 0, 30, 38},
                           {side ? row_x - 28 : row_x + 219, row_y + 4, 38, 30});
        }
    }
    DrawFocus(graphics, side);
    graphics.SetTransform();
}

// [Read] 0x001a2a28: with +0x10c between 4 and 12 the same glow as the spells on the focused entry, with or without
// "More info": portrait (skills) 120x120, effect 30x30, item 80x80, resistance 82x72. [Verified in game].
void Battle::DrawFocus(Graphics& graphics, int side) {
    if (!focus_part_ || selected_side_ != side) return;
    const float x = side == 0 ? 50.0f : 724.0f, y = 50;
    const auto i = static_cast<float>(focus_index_);
    SDL_FRect area{};
    switch (*focus_part_) {
        case cGameMenu::Part::Skills: area = {x + 6, y + 21, 120, 120}; break;
        case cGameMenu::Part::Effects:
            area = {x + 6 + 26.0f * static_cast<float>(focus_index_ % 4),
                    y + 112 - 26.0f * static_cast<float>(focus_index_ / 4), 30, 30};
            break;
        case cGameMenu::Part::Items:
            area = {x + 54 + 62.0f * static_cast<float>(focus_index_ % 2),
                    y + 137 + 62.0f * static_cast<float>(focus_index_ / 2), 80, 80};
            break;
        case cGameMenu::Part::Resistances: area = {x - 5 + 60 * i, y + 263, 82, 72}; break;
    }
    graphics.Sheet(kBattleMisc, {0, 206, 200, 50}, area);
}

void Battle::DrawBoard(Graphics& graphics, const cGameMenu* menu) {
    if (wide_) graphics.SetTransform(wide::kScale, wide::kShiftX, wide::kShiftY);
    DrawGems(graphics, shown_.grid, movements_);
    if (menu) DrawCursor(graphics, *menu);
    if (hint_) DrawHint(graphics);
    graphics.SetTransform();
}

void Battle::SetHint(bool shown, double seconds) {
    constexpr double kFadeIn = 1;  // seconds
    if (!shown) {
        hint_.reset();
        hint_fade_ = 0;
        return;
    }
    if (!hint_) {
        const BestMove move = loop_->Hint();
        if (move.score > -10000) hint_ = move;
    }
    hint_fade_ = std::min(1.0f, hint_fade_ + static_cast<float>(seconds / kFadeIn));
}

void Battle::DrawHint(Graphics& graphics) const {
    const Uint8 alpha = static_cast<Uint8>(hint_fade_ * static_cast<float>(200 + 55 * std::sin(clock_ * 6)));
    // A single outline around the two cells: light between two dark ones, visible on gems of every colour.
    const SDL_FRect pair{kGridX + static_cast<float>(hint_->x) * kCell, kGridY + static_cast<float>(hint_->y - 1) * kCell,
                         hint_->horizontal ? 2 * kCell : kCell, hint_->horizontal ? kCell : 2 * kCell};
    // Outside the two cells, against their edges: the gems stay uncovered.
    for (int inset = -10; inset < 0; inset += 2) {
        const bool light = inset > -10 && inset < -2;
        const float by = static_cast<float>(inset);
        graphics.Frame({pair.x + by, pair.y + by, pair.w - 2 * by, pair.h - 2 * by},
                       light ? SDL_Color{255, 250, 120, alpha} : SDL_Color{0, 0, 0, alpha});
    }
}

void Battle::FollowCursor(const cGameMenu& menu) {
    using Mode = cGameMenu::Mode;
    const auto before = static_cast<Mode>(cursor_mode_);
    const Mode now = menu.mode();
    const char* ring = duel_ && shown_.current == 1 ? "P2" : "";  // port: the red rings
    // [Read] 0x00112970: choice, cancellation and confirmation of the target. A swap brings the state back to grid
    // without effects of its own (the swap starts them): it is recognised because there are steps to show.
    if (before == Mode::Grid && now == Mode::Gem) CellEffect(std::string("SpellSelectGem0") + ring, menu.x(), menu.y());
    if (before == Mode::Gem && now == Mode::Grid && !Busy()) CellEffect(std::string("SpellDeselectGem") + ring, cursor_x_, cursor_y_);
    if (before == Mode::Target && now == Mode::Grid) {
        if (Busy()) {
            CellEffect(std::string("SpellSelectGem0") + ring, cursor_x_, cursor_y_);
            CellEffect(std::string("SpellSelectGem1") + ring, cursor_x_, cursor_y_);
        } else {
            CellEffect(std::string("SpellDeselectGem") + ring, cursor_x_, cursor_y_);
        }
    }
    cursor_mode_ = static_cast<int>(now);
    cursor_x_ = menu.x();
    cursor_y_ = menu.y();
}

void Battle::DrawCursor(Graphics& graphics, const cGameMenu& menu) {
    using Mode = cGameMenu::Mode;
    if (menu.mode() == Mode::Spells || menu.mode() == Mode::EnemySpells || menu.mode() == Mode::Info) {
        return;  // [Read] 0x00112970: the focus is on a panel, the ring on the board disappears
    }
    const bool mine = shown_.current == 0 || duel_;
    if (mine && Busy()) return;
    DrawRing(graphics, menu.x(), menu.y(), menu.mode() == Mode::Gem || menu.mode() == Mode::Target, !mine, clock_,
             duel_ && shown_.current == 1, wide_);  // port: in the duel the second player has the red ring
}

// [Read] 0x001082a8 and 0x00108030: half-second fade, still up to 3 s, off at 5 s. [Verified] with the first companion;
// the following slots are read from 0x00107c00.
void Battle::DrawCompanions(Graphics& graphics) {
    constexpr SDL_FPoint kPlaces[4] = {{100, 200}, {400, 400}, {300, 150}, {50, 400}};
    for (std::size_t i = 0; i < std::min<std::size_t>(companions_.size(), 4); ++i) {
        const double age = companion_time_ - 0.5 - 2.0 * static_cast<double>(i);
        if (age < 0 || age >= 5) continue;
        const float alpha = static_cast<float>(std::clamp(age < 3 ? age / 0.5 : (5 - age) / 2, 0.0, 1.0));
        const CompanionBanner& banner = companions_[i];
        const float x = kPlaces[i].x, y = kPlaces[i].y;
        const auto piece = [&](const char* bitmap, SDL_FRect source, SDL_FRect target) {
            graphics.Tinted(bitmap, source, target, {255, 255, 255, static_cast<Uint8>(255 * alpha)}, 0);
        };
        piece("bmp_skin_dlgmain", {320, 193, 192, 192}, {x, y, 192, 192});
        constexpr float kStrips[4][3] = {{-4, 192, 200}, {-30, -30, 252}, {-20, -20, 232}, {-10, -10, 212}};
        const std::vector<std::string> described = graphics.Wrap("font_system", banner.description, 200);
        for (const auto& strip : kStrips) {
            // The one below the panel stretches as far as the description reaches (in the game it is taller than 80).
            const float height = strip[1] > 0 ? std::max(0.4f * strip[2], 20.0f * described.size() + 8) : 0.4f * strip[2];
            piece("bmp_skin_dlgmain", {0, 224, 50, 20}, {x + strip[0], y + strip[1], strip[2], height});
        }
        graphics.Sheet(banner.portrait, {0, 0, 256, 256}, {x + 17, y + 48, 128, 128}, false, alpha);
        piece("bmp_speechbubble", {0, 0, 480, 128}, {x + 128, y + 10, 480, 128});
        // The texts have no transparency: they appear halfway through the fade.
        if (alpha < 0.5f) continue;
        const int left = static_cast<int>(x), top = static_cast<int>(y);
        graphics.Text("font_button", banner.name, left + 96, top - 24, kTextCenter);
        int line = 0;
        for (const std::string& row : graphics.Wrap("font_speech", banner.speech, 440)) {
            graphics.Text("font_speech", row, left + 148, top + 20 + 20 * line++);
        }
        line = 0;
        for (const std::string& row : described) {
            graphics.Text("font_system", row, left + 96, top + 192 + 20 * line++, kTextCenter);
        }
    }
}

// [Read] 0x00113a28 and 0x00116fc0: a `bmp_resistspell` circle on the caster that grows from 257 to 512 points, spins
// and vanishes in 2 s, with "Spell resisted" in the element's colour.
void Battle::DrawResisted(Graphics& graphics) const {
    static const char* const kFonts[4] = {"font_msg_green", "font_msg_red", "font_msg_yellow", "font_msg_cyan"};
    for (const Resisted& entry : resisted_) {
        const int k = std::clamp(entry.element, 1, 4) - 1;
        const float t = static_cast<float>(entry.age / 2), alpha = 1 - t;
        const float x = entry.side == 0 ? 316 + 20 * t : 708 - 20 * t, y = 380;
        const float side = 512 - 255 * alpha;
        const SDL_FPoint at = Placed(x, y);
        graphics.Tinted("bmp_resistspell", {256.f * (k % 2), 256.f * (k / 2), 256, 256},
                        {at.x - side / 2, at.y - side / 2, side, side},
                        {255, 255, 255, static_cast<Uint8>(255 * alpha)}, -alpha * 57.3);
        graphics.Text(kFonts[k], game_.Text("[SPELLRESISTED]"), static_cast<int>(at.x), static_cast<int>(at.y) - 20,
                      kTextCenter, alpha);
    }
}

void Battle::Draw(Graphics& graphics, const cGameMenu* menu) {
    if (wide_) DrawWideBackdrop(graphics);
    else graphics.Cover("Assets/Skin/Skin_Backdrop_Battle.png", {0, 0, 1024, 768});
    // "My spells" are those of the mover.
    using Mode = cGameMenu::Mode;
    const bool listing = menu && !Busy() && (shown_.current == 0 || duel_) &&
                         (menu->mode() == Mode::Spells || menu->mode() == Mode::EnemySpells || menu->mode() == Mode::Info);
    const bool info = listing && menu->mode() == Mode::Info;
    const bool other = listing && (info ? menu->info_enemy() : menu->mode() == Mode::EnemySpells);
    selected_side_ = !listing ? -1 : other ? 1 - MoverSide() : MoverSide();
    selected_slot_ = listing && !info ? menu->slot() : -1;
    focus_part_ = info ? std::optional(menu->part()) : std::nullopt;
    focus_index_ = info ? menu->slot() : 0;
    if (menu) FollowCursor(*menu);
    DrawBoard(graphics, menu);
    for (int side = 0; side < 2; ++side) DrawPanel(graphics, side);
    effects_->Draw(graphics);
    if (wide_) {
        graphics.SetTransform(wide::kScale, wide::kShiftX, wide::kShiftY);
        grid_effects_->Draw(graphics);
        graphics.SetTransform();
    }
    // [Read] 0x00114000: the turns to skip next to the marker (GameMenu.xml, icon_missturn0 and 1).
    for (int i = 0; i < 2; ++i) {
        if (shown_.missed[i] <= 0) continue;
        graphics.Draw(DrawImage{"img_missturn_" + std::to_string(std::min(shown_.missed[i], 5)), i == 0 ? 56 : 728 + (wide_ ? static_cast<int>(wide::kShift) : 0), 71,
                                120, 32});
    }
    DrawResisted(graphics);
    if (wide_) graphics.SetTransform(1, wide::kCentre);
    DrawCompanions(graphics);
    graphics.SetTransform();
    // [Read] 0x00114000: the turn marker, a halo (anim_shieldglow) and the green or red shield at the centre.
    const int side = shown_.current == 1 ? 1 : 0;
    const float left = side == 0 ? 393.0f : 506.0f;
    static const int kGlow[6] = {0, 1, 2, 3, 2, 1};
    const float glow = 216 + 65.0f * static_cast<float>(kGlow[static_cast<int>(clock_ / 0.15) % 6]);
    // In 16:9 it sits in the space between the box and the grid, at the height of the line between the first and second
    // row.
    const float marker_x = !wide_ ? left : side == 0 ? 353.0f - 64 : 1013.0f - 64, marker_y = wide_ ? 198.0f - 64 : 72;
    graphics.Sheet("Assets/Skin/Skin_Gems_Grid.png", {glow, 216, 64, 64}, {marker_x, marker_y, 128, 128});
    graphics.Sheet(kBattleMisc, {173 + 33.0f * static_cast<float>(static_cast<int>(clock_ / 0.09) % 9), 33.0f * side, 32, 32},
                   {marker_x + 48, marker_y + 48, 32, 32});
    graphics.Text("font_button", title_.empty() ? game_.Text("[BATTLE]") : title_,
                  wide_ ? 683 : 512, wide_ ? 681 : 618, kTextCenter);
    for (const Floating& text : floating_) {
        const float left = static_cast<float>(text.age / text.life);
        // In 16:9 the board's writings are enlarged with it.
        const bool board = wide_ && wide::OnBoard(text.x, text.y);
        const float size = board ? wide::kScale : 1;
        const SDL_FPoint at = board ? SDL_FPoint{text.x * size + wide::kShiftX, text.y * size + wide::kShiftY}
                                    : Placed(text.x, text.y);
        const float rise = text.rise * size;
        graphics.Text(text.font, text.text, static_cast<int>(at.x), static_cast<int>(at.y + rise * text.age),
                      kTextCenter, text.fades && left > 0.5f ? std::max(0.0f, 2 - 2 * left) : 1.0f, size);
    }
    if (banner_time_ > 0) {
        const SDL_FPoint at = Placed(512, 370);
        graphics.Text("font_msg_yellow", banner_, static_cast<int>(at.x), static_cast<int>(at.y), kTextCenter);
    }
    if (!listing) return;
    // "More info" below the chosen list (GameMenu.xml: icon_help_ly/ry, str_help_ly/ry).
    const bool right = selected_side_ == 1;
    // The help boxes follow their panel.
    struct Restore {
        Graphics& graphics;
        ~Restore() { graphics.SetTransform(); }
    } restore{graphics};
    if (wide_) graphics.SetTransform(1, right ? wide::kShift : 0);
    graphics.Draw(DrawImage{"img_gamepad_y", right ? 778 : 92, 712, 30, 30});
    graphics.Text("font_small", game_.Text("[MOREINFO_]"), right ? 814 : 128, 713, kTextLeft);
    if (!menu->help()) return;
    if (info) return DrawInfoBox(graphics, *menu, selected_side_);
    const Combatant& owner = shown_.fighters[selected_side_];
    if (selected_slot_ >= static_cast<int>(owner.spells.size())) return;
    const std::string& code = owner.spells[static_cast<std::size_t>(selected_slot_)];
    // [Read] 0x00119858 (img_help_gm), above the chosen row; [Read] 0x0011f2c8: description and detail wrap at two
    // thirds of the longer of the two (at least 200, at most half a screen); the box is the longest line plus 10.
    const std::string desc = game_.Text("[SPELL_" + code + "_DESC]"), detail = game_.Text("[SPELL_" + code + "_DETL]");
    const int wrap = std::clamp(
        std::max(graphics.Width("font_small", desc), graphics.Width("font_small", detail)) * 2 / 3, 200, 512);
    const std::string help = desc + "\n" + detail;
    int widest = graphics.Width("font_system_dark", SpellName(code));
    for (const std::string& line : graphics.Wrap("font_small", help, wrap)) {
        widest = std::max(widest, graphics.Width("font_small", line));
    }
    const int width = widest + 12;  // HelpBox wraps at `width - 12`
    // [Read] 0x00117938: "Recharge: N turns" between the name and the description.
    const Spell* spell = spells_.Find(code);
    const std::string warning = spell && spell->cooldown > 0 && game_.texts
                                    ? game_.texts->FormatInt(spell->cooldown == 1 ? "[COOLDOWN_N1]" : "[COOLDOWN_N2]", spell->cooldown)
                                    : std::string();
    graphics.HelpBox(static_cast<float>(right ? 1024 - 60 - width : 60), 364 + 50.0f * static_cast<float>(selected_slot_),
                     static_cast<float>(width), SpellName(code), help, 2, 32, 26, nullptr, warning);
}

// [Read] 0x00117938 and 0x00119858, states 2..9, 0x1e..0x25 and 100..: resistances, items and effects. The box is above
// the entry (points from the panel `pad_gamechar0/1`, x 50 or 835), without going past the margin of 60; the text wraps
// as for the spells ([Read] 0x0011f2c8).
void Battle::DrawInfoBox(Graphics& graphics, const cGameMenu& menu, int side) {
    using Part = cGameMenu::Part;
    if (menu.part() == Part::Skills) return DrawSkillsBox(graphics, side);
    const Combatant& c = shown_.fighters[side];
    const int index = menu.slot();
    const float pad = side == 0 ? 50.0f : 835.0f;
    std::string title, first, second, warning;
    float left = 0, bottom = 0;
    const auto number = [this](const std::string& key, int value) {
        return game_.texts ? game_.texts->FormatInt(key, value) : game_.Text(key);
    };
    if (menu.part() == Part::Resistances) {
        const std::string key = "[HELP_RESISTANCE" + std::to_string(index);
        title = game_.Text(key + "]");
        first = number(key + "a]", std::min(c.spell_resistance.at(static_cast<std::size_t>(index)), 100));
        second = game_.Text(key + "b]");
        left = pad + 11 + 60.0f * static_cast<float>(index);
        bottom = 321;
    } else if (menu.part() == Part::Items) {
        const std::string& code = c.items.at(static_cast<std::size_t>(index));
        if (code.empty()) return;
        title = game_.Text("[ITEM_" + code + "_NAME]");
        first = game_.Text("[ITEM_" + code + "_POWER]");
        left = pad + 9;
        bottom = 233 + 30.0f * static_cast<float>(index);
    } else {
        if (index >= static_cast<int>(c.effects.size())) return;
        const ActiveEffect& effect = c.effects[static_cast<std::size_t>(index)];
        const auto texts = effect_texts_.find(effect.code);
        if (texts == effect_texts_.end()) return;
        title = game_.Text(texts->second.first);
        first = game_.Text(texts->second.second);
        warning = effect.duration < 1    ? game_.Text("[STATUS_DURATION3]")
                  : effect.duration == 1 ? number("[STATUS_DURATION1]", effect.duration)
                                         : number("[STATUS_DURATION2]", effect.duration);
        left = pad + 9 + 26.0f * static_cast<float>(index % 4);
        bottom = 157 - 26.0f * static_cast<float>(index / 4);
    }
    const int wrap = std::clamp(
        std::max(graphics.Width("font_small", first), graphics.Width("font_small", second)) * 2 / 3, 200, 512);
    const std::string help = second.empty() ? first : first + "\n" + second;
    int widest = std::max(graphics.Width("font_system_dark", title), graphics.Width("font_small", warning));
    const std::vector<std::string> lines = graphics.Wrap("font_small", help, wrap);
    for (const std::string& line : lines) widest = std::max(widest, graphics.Width("font_small", line));
    const int width = widest + 12;
    const float height = static_cast<float>(62 + 26 * (static_cast<int>(lines.size()) - 1) + (warning.empty() ? 0 : 20));
    const float x = std::max(60.0f, std::min(left - static_cast<float>(width / 2), static_cast<float>(1024 - 60 - width)));
    graphics.HelpBox(x, std::max(bottom, 60 + height), static_cast<float>(width), title, help, 2, 32, 26, nullptr, warning);
}

// [Read] states 0 and 1: the seven skills (red if reduced, blue if increased with respect to the base), 305x192 at the
// top.
void Battle::DrawSkillsBox(Graphics& graphics, int side) {
    static const char* const kNames[7] = {"[EARTHMASTERY]", "[FIREMASTERY]", "[AIRMASTERY]", "[WATERMASTERY]",
                                          "[BATTLE]",       "[CUNNING]",     "[MORALE]"};
    constexpr float kRows[7] = {3, 29, 55, 81, 111, 137, 163};
    const float x = side == 0 ? 60.0f : 659.0f, y = 60, width = 305, height = 192;
    graphics.Tinted("bmp_skin_buttmisc", {462, 0, 50, 50}, {x, y, width, height}, {255, 255, 255, kHelpAlpha}, 0);
    for (const SDL_FRect& edge : {SDL_FRect{x + 1, y + 1, width - 3, 2}, SDL_FRect{x + 1, y + height - 2, width - 3, 2},
                                  SDL_FRect{x + 1, y + 1, 2, height - 3}, SDL_FRect{x + width - 2, y + 1, 2, height - 3}}) {
        graphics.Fill(edge, {100, 180, 240, 255});
    }
    Combatant fighter = shown_.fighters[side];  // the handlers may change whom they query
    for (int i = 0; i < 7; ++i) {
        const int top = static_cast<int>(y + kRows[i]);
        graphics.Blit("bmp_charicons", {32.0f * static_cast<float>(i), 0, 32, 32}, {x + 5, y + kRows[i] + 5, 18, 18});
        graphics.Text("font_small", game_.Text(kNames[i]), static_cast<int>(x) + 31, top);
        const int base = fighter.skills[static_cast<std::size_t>(i)], now = Skill(fighter, i);
        graphics.Text(now < base ? "font_small_red" : now > base ? "font_small_blue" : "font_small", std::to_string(now),
                      static_cast<int>(x) + 249, top);
    }
}

// "Player N wins" with the gains of the two ([Verified] in game: the same window as the victory).
BattleSummary Battle::DuelSummary() const {
    BattleSummary summary;
    const bool first = hero_->life > 0;
    summary.outcome = first ? BattleSummary::Outcome::Player1Wins : BattleSummary::Outcome::Player2Wins;
    summary.multiplayer = true;
    summary.gold = hero_->gold - start_gold_;
    summary.xp = hero_->xp - start_xp_;
    summary.other_gold = monster_->gold - rival_gold_;
    summary.other_xp = monster_->xp - rival_xp_;
    summary.cunning = (first ? *hero_ : *monster_).skills[5];
    return summary;
}

namespace {

// One more battle, also against that monster: battles in the low 16 bits of the entry, victories in the high ones.
void Count(SaveHero& hero, const std::string& monster, bool won) {
    ++hero.battles;
    if (won) ++hero.wins;
    const std::uint32_t added = 1u + (won ? 0x10000u : 0u);
    for (SaveEntry& entry : hero.monster_record) {
        if (entry.code != monster) continue;
        entry.value += added;
        return;
    }
    hero.monster_record.push_back({monster, added});
}

}  // namespace

namespace {

// The record names are UTF-16 (basic plane only: the game's languages are enough).
std::u16string Utf16(const std::string& text) {
    std::u16string wide;
    for (std::size_t i = 0; i < text.size();) {
        const unsigned char first = static_cast<unsigned char>(text[i++]);
        const int more = first >= 0xe0 ? 2 : first >= 0xc0 ? 1 : 0;
        char32_t code = more == 2 ? first & 0x0f : more == 1 ? first & 0x1f : first;
        for (int k = 0; k < more && i < text.size(); ++k) code = code << 6 | (static_cast<unsigned char>(text[i++]) & 0x3f);
        wide.push_back(static_cast<char16_t>(code));
    }
    return wide;
}

}  // namespace

HiScoreEntry Battle::ScoreEntry(int difficulty) const {
    const auto fighter = [](const Combatant& c) {
        return ScoreFighter{c.level, c.max_life, c.life, static_cast<int>(c.spells.size())};
    };
    ScoreBattle battle;
    battle.won = hero_->life > 0;
    battle.rounds = loop_->Turn();
    // [Unclear] the +0x30 counter of the turns: no writer found, stays 0.
    battle.mode = duel_ ? 4 : 0;
    battle.difficulty = difficulty;
    HiScoreEntry entry;
    entry.score = BattleScore(fighter(*hero_), {fighter(*monster_)}, battle);
    entry.name = Utf16(names_[0]);
    entry.profession = Utf16(class_name_);
    entry.opponent = Utf16(names_[1]);
    entry.level = hero_->level;
    return entry;
}

void Battle::Abandon(SaveHero& hero) const { Count(hero, monster_code_, false); }

BattleSummary Battle::Apply(SaveHero& hero, const ProfessionData* profession) const {
    const bool won = hero_->life > 0;
    BattleSummary summary;
    summary.outcome = won ? BattleSummary::Outcome::Victory : BattleSummary::Outcome::Defeat;
    const Reward& reward = loop_->reward();
    summary.gold = loop_->battle_gold();
    summary.xp = loop_->battle_xp();
    summary.victory_gold = reward.gold;
    summary.victory_xp = reward.xp;
    summary.cunning_gold = reward.bonus_gold;
    summary.cunning_xp = reward.bonus_xp;
    summary.cunning = hero_->skills[5];
    hero.gold += hero_->gold - start_gold_;
    hero.xp = std::min(hero.xp + hero_->xp - start_xp_, 99999);
    Count(hero, monster_code_, won);
    if (profession) summary.level_up = hero.LevelUp(*profession) > 0;
    return summary;
}

}  // namespace wargstone::port
