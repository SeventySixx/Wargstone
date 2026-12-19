// Posizioni e ritagli portati da `tools/battle_screen.py`, confrontato col gioco. I tempi delle pause fra i passi e
// le scritte dei cambiamenti di vita sono nostri ([Pianificato] effetti, particelle e messaggi originali).
#include "Battle.hpp"

#include <algorithm>
#include <cstdlib>

#include "GameData.hpp"
#include "Lists.hpp"
#include "WideLayout.hpp"

namespace wargstone::port {

namespace {

// [Letta] 0x001a8960..0x001a8aa8: ritaglio in Skin_Gems_Grid, lato disegnato e rientro.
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

// Il centro, sullo schermo 16:9, del simbolo accanto al contatore dell'oro o dell'esperienza.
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
            if (top < kGridY - kCell) continue;  // le gemme in arrivo restano sopra il tabellone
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
    // Il gioco disegna l'anello 1 punto a destra e in basso rispetto al centro della casella; in 16:9, dove il
    // tabellone è ingrandito e lo scarto si nota, lo si centra (porting).
    const float nudge = centred ? 0.0f : 1.0f;
    const float cx = kGridX + (static_cast<float>(x) - 1) * kCell + nudge,
                cy = kGridY + (static_cast<float>(y) - 1) * kCell + nudge;
    SDL_Color tint{255, 255, 255, 255};
    if (waiting) {
        tint = {128, 128, 128, 102};  // [Letta] grigio e trasparente nel turno del mostro
    } else if (picking && red) {
        // Porting: sull'anello rosso i tre colori lo spegnerebbero, pulsa solo la luminosità.
        const auto value = static_cast<Uint8>(200 + 55 * SDL_sin(clock * 8));
        tint = {value, value, value, 255};
    } else if (picking) {
        // [Letta] rosso, verde e blu che moltiplicano l'anello, rimbalzando fra 50 e 240 a ogni fotogramma
        // ([Ipotesi] 50 al secondo).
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
    // [Ipotesi] i punti: il centro della casella o del ritratto.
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
        // [Ipotesi] al centro del tabellone o sotto il ritratto; righe successive più in basso.
        const float x = target == 0 ? 175.f : target == 1 ? 849.f : 512.f;
        const float y = (target < 0 ? 330.f : 150.f) + 24.f * static_cast<float>(self->pending_messages_.size() % 4);
        SDL_LogDebug(SDL_LOG_CATEGORY_APPLICATION, "messaggio %s", self->game_.Text(text).c_str());
        self->pending_messages_.push_back({self->game_.Text(text), kFonts[std::clamp(colour, 0, 6)], x, y});
    });
    // [Letta] un'animazione su un combattente parte 50 punti sotto il centro del ritratto (0x001bc690), su una casella
    // al suo centro (0x001ad8a8); le particelle al centro di entrambi ([Ipotesi] per le caselle: 49 punti nell'originale).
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
    // [Verificato in gioco] il pannello mostra l'oro e l'esperienza dell'eroe, non solo quelli presi ora.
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
        if (text == "Turno extra") self->pending_banner_ = "[EXTRATURN]";
        // [Letto] 0x001a9e78 e 0x00113a28.
        if (text.starts_with("Nessuna mossa possibile")) self->pending_sounds_.push_back("snd_manadrain");
        if (text == "Incantesimo contrastato") {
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
            SDL_Log("lezione non letta: %s", lesson->file.c_str());
        }
    }
    // Prima del tabellone iniziale si vedono i combattenti.
    self->shown_.fighters[0] = *self->hero_;
    self->shown_.fighters[1] = *self->monster_;
    self->loop_->Start(first);
    // [Verificato in gioco] la partita si apre con «Avvio della partita...» e la fascia di chi comincia
    // ([Letto] 0x00166268, tipi 4 e 5; [Ipotesi] la durata dell'avvio).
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
    if (!duel_) again(names_[1]);  // nel duello è il nome di un eroe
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
        SDL_Log("errore di script: %s", scripts_.errors()[i].c_str());
    }
    return played;
}

void Battle::Record(BattleStep step) {
    Frame frame;
    frame.step = step;
    frame.grid = loop_->grid();
    frame.fighters[0] = *hero_;
    frame.fighters[1] = *monster_;
    frame.current = loop_->turns().order.empty() ? 0 : loop_->Current();  // il tabellone nasce prima dei turni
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

// I suoni di un passo ([Letto] gli eventi, docs/analysis/audio.md; qui ricavati dalle differenze).
void Battle::SoundsFor(const Frame& frame) {
    for (const std::string& tag : frame.sounds) Sound(tag);
    // [Letto] 0x001acd38 + [Verificato in PCSX2, 2026-12-16, 0x001ad1b0]: un suono per ogni premio di ogni linea
    // (terra, fuoco, aria, acqua, teschi, oro, esperienza), insieme al «+N»; una linea con più premi o più linee
    // dello stesso tipo suonano più volte (es. 4 `snd_water` in un'esplosione di teschi rossi).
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
        // [Letto] 0x001ac2d8: teschi rossi e jolly hanno un suono loro.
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
        // [Letto] 0x001ab6d8: un suono per cascata dalla seconda; alla quinta lo sforzo eroico.
        if (++cascade_ >= 2) Sound("snd_cascade" + std::to_string(std::min(cascade_ - 1, 6)));
        // [Letto] 0x001ac2d8 e 0x001ab6d8: le fasce delle linee da 4 e 5 e dello sforzo eroico.
        for (const LineGain& gain : frame.gains) {
            if (gain.cells.size() < 4) continue;
            // [Letto] 0x001ac2d8: ogni linea da 4 o 5 suona `snd_extraturn`, anche se il turno extra c'è già
            // (il registro «Turno extra» compare solo la prima volta e non basta).
            Sound("snd_extraturn");
            const auto [column, row] = gain.cells[(gain.cells.size() - 1) / 2];
            const float x = 312 + (static_cast<float>(column) + 0.5f) * 50;
            const float y = 196 + (static_cast<float>(row) - 0.5f) * 50;
            banners_.push_back({gain.cells.size() >= 5 ? 200.0f : 100.0f, x, y - 20, x, y - 40});
        }
        if (cascade_ == 5) banners_.push_back({400, 512, 384, 512, 512});
        if (cascade_ == 5 && (frame.current == 0 || duel_)) {
            // [Verificato in PCSX2, 2026-12-16] ordine dell'originale: voce (0x001ab828), poi effetto (0x001ab834)
            Sound("snd_voice_heroiceffort");
            Sound("snd_heroiceffort");
        }
    }
    if (frame.step == BattleStep::Swapped || frame.step == BattleStep::Cast || frame.step == BattleStep::Settled) {
        cascade_ = 0;
    }
    // [Letto] 0x00186e48: una volta per battaglia, con l'eroe fra 1 e 10 punti vita.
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
            StartEffect("NewTurn", frame.current == 0 ? 459 : 572, 121);  // [Letto] 0x00114000
        }
        turn_owner_ = frame.current;
    }
}

// [Letto] 0x001a97a8: per ogni gemma abbinata la particella <Colore>Sparkle e una scia di mezzo secondo verso la barra
// del suo colore, l'oro o l'esperienza di chi muove; dai teschi parte una saetta verso il ritratto avversario.
// Arrivi di 0x001152d0, dall'angolo di icon_gamechar0/1. [Ipotesi] la scintilla bianca dei teschi.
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
            // In 16:9 i contatori di oro ed esperienza sono altrove: la scia arriva al loro simbolo.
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

// [Letto] 0x001ac2d8 e 0x001acd38: per ogni linea un «+N» per premio, nel colore della voce, dal centro delle gemme
// (20 punti sopra, ognuno 32 più su del precedente); scende di 80 punti in 2,6 s e svanisce nella seconda metà.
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
        // [Letto] 0x001acd38: «Jolly!» sale da 32 a 80 punti sopra il centro, nel colore della linea.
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

// [Letto] 0x001aa1d8: le due celle che il mostro sta per scambiare, con l'anello rosso.
void Battle::ShowEnemyMove(const Action& action) {
    CellEffect("MoveGemAI_0", action.x1, action.y1);
    CellEffect("MoveGemAI_1", action.x2, action.y2);
}

// Passa al fotogramma: avvia i movimenti fra il tabellone mostrato e il nuovo, e le scritte dei cambiamenti.
void Battle::Show(const Frame& frame) {
    SoundsFor(frame);
    // [Letto] 0x001a9e78: senza mosse, la fascia «Prosciuga-Mana» per 5 s.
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
        // Con la mossa non valida il danno compare sul tabellone (sotto).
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
        // [Letto] 0x001a8dd8: a ogni scambio valido un anello si allarga sulle due gemme, verde o rosso per il mostro.
        // Porting: anche il secondo giocatore della sfida ha l'anello rosso.
        const char* ring = frame.current != 1 ? "SwapGem" : duel_ ? "SwapGemP2" : "SwapGemAI";
        CellEffect(ring, a.x1, a.y1);
        CellEffect(ring, a.x2, a.y2);
        movements_.AddSwap(a.x1 - 1, a.y1, a.x2 - 1, a.y2, true);
        movements_.AddSwap(a.x2 - 1, a.y2, a.x1 - 1, a.y1, false);
        return;  // il tabellone cambia quando lo scambio arriva
    }
    if (frame.step == BattleStep::Refused) {
        const Action& a = frame.action;
        // [Letto] 0x001a8dd8: le gemme vanno una verso l'altra e tornano, con `snd_illegal`.
        Sound("snd_illegal");
        const int mover = frame.current == 1 ? 1 : 0;
        const int damage = shown_.fighters[mover].life - frame.fighters[mover].life;
        if (damage > 0) Sound("snd_damage");
        // [Verificato in gioco] «Mossa non consentita» e il danno, dalla prima gemma dello scambio: la scritta sale di
        // 20 punti da 20 sopra, il numero scende di 80, in 2,6 s.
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
        // [Letto] 0x001a9e78: le gemme volano via verso il basso; il tabellone nuovo arriva dopo 3 s ed entra dall'alto.
        const cGridManager falling = shown_.grid;
        for (int x = 0; x < cGridManager::kWidth; ++x) {
            for (int y = 1; y < cGridManager::kRows; ++y) {
                if (falling.at(x, y) == Gem::Empty) continue;
                movements_.AddManaDrain(x, y, SDL_randf(), SDL_rand(9) - 4, SDL_rand(9) - 2);  // [Letto] 0x001a7980
            }
        }
        shown_ = frame;
        shown_.grid = falling;  // ogni cella si svuota quando la sua gemma è uscita
        wait_ = 1.2;            // con la caduta, circa 3 s
        return;
    }
    shown_ = frame;
    wait_ = frame.step == BattleStep::Cleared ? 0.3 : frame.step == BattleStep::Cast ? 0.9 : 0.05;
}

// [Letto] 0x00114688: sull'icona dell'oggetto la particella ItemSparkle, che scorre fino a 80 punti a destra in 1 s.
void Battle::ShowItems(const Frame& frame) {
    for (const auto& [side, slot] : frame.items) {
        // [Letto] 0x001147b8..0x001147e4 + [Verificato in PCSX2, 2026-12-16]: il suono, con soglia di 500 ms.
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
    // Il lampo del turno nuovo segue il segnalino.
    if (wide_ && name == "NewTurn") return effects_->Start(name, x < 512 ? 355 : 1015, 183);
    const SDL_FPoint at = Placed(static_cast<float>(x), static_cast<float>(y));
    effects_->Start(name, static_cast<int>(at.x), static_cast<int>(at.y));
}

// In 16:9 fulmini e scie che toccano il tabellone si ingrandiscono con lui.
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

// In 16:9 la griglia è un riquadro del fondo originale ingrandito.
void DrawWideGrid(Graphics& graphics, const std::string& back) {
    constexpr float kMargin = 6;
    graphics.Sheet(back, {(312 - kMargin) / 2, (196 - kMargin) / 2, (400 + 2 * kMargin) / 2, (400 + 2 * kMargin) / 2},
                   {wide::kGridX - kMargin * wide::kScale, wide::kGridY - kMargin * wide::kScale,
                    wide::kGridSide + 2 * kMargin * wide::kScale, wide::kGridSide + 2 * kMargin * wide::kScale});
}

// Il fondo largo composto coi pezzi di quelli originali (immagini a metà misura): i due lati interi di `sides` ai
// bordi, al centro una fascia della battaglia senza griglia ripetuta a specchio.
void DrawWideFrame(Graphics& graphics, const std::string& sides) {
    const std::string back = "Assets/Skin/Skin_Backdrop_Battle.png";
    // `from` in punti dello schermo 4:3, `flip`: 1 = specchiato, 2 = capovolto.
    const auto piece = [&graphics](const std::string& image, SDL_FRect from, SDL_FRect to, int flip = 0) {
        graphics.Sheet(image, {from.x / 2, from.y / 2, from.w / 2, from.h / 2}, to, (flip & 1) != (flip >> 1), 1,
                       flip & 2 ? 180 : 0);
    };
    // Ripete `tile` a specchio fra le colonne 302 e 1064, a partire dall'altezza `top`.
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
    // La fascia rossa in alto e in basso è una sfumatura: si allunga intera, fra i bordi laterali, senza giunte.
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
    // Al posto dei simboli disegnati nel fondo, le gemme del gioco rimpicciolite (ritagliate alla parte visibile).
    const auto gem = [&](SDL_FRect source, float cx, float cy, float size) {
        const float scale = size / std::max(source.w, source.h);
        graphics.Sheet(kGems, source, {cx - source.w * scale / 2, cy - source.h * scale / 2, source.w * scale,
                                       source.h * scale});
    };
    for (const float base : {194.0f, 868 + wide::kShift}) {  // sotto le barre del mana
        for (int n = 0; n < 4; ++n) {
            const float cx = base + 30.0f * static_cast<float>(n);
            const float original = base > 512 ? cx - wide::kShift : cx;
            piece({original + 14, 146, 1, 23}, {cx - 14, 146, 28, 23});
            gem({72.0f * static_cast<float>(n), 2, 71, 66}, cx, 162, 24);
        }
    }
    for (int side = 0; side < 2; ++side) {  // oro ed esperienza
        const SDL_FPoint gold = WideCounter(side, false), xp = WideCounter(side, true);
        gem({436, 2, 65, 66}, gold.x, gold.y, 30);
        gem({363, 2, 64, 64}, xp.x, xp.y, 30);
    }
}

bool Battle::CountDown(double seconds) {
    if (turn_seconds_ <= 0) return false;
    // Durante le animazioni e il turno del mostro il conto è fermo, e riparte da capo al turno successivo.
    if (Busy() || loop_->Over() || (loop_->Current() != 0 && !duel_)) {
        time_left_ = turn_seconds_;
        return false;
    }
    const int before = static_cast<int>(time_left_);
    time_left_ -= seconds;
    if (time_left_ > 0) {
        // [Letto] cGameMenu::vf03: un ticchettio a ogni secondo che passa.
        if (static_cast<int>(time_left_) != before) Sound("snd_tick");
        return false;
    }
    Sound("snd_damage");  // [Letto] 0x00110060
    Sound("snd_forceendturn");
    time_left_ = turn_seconds_;
    last_action_ = {};
    loop_->Pass();
    return true;
}

void Battle::Update(double seconds) {
    clock_ += seconds;
    // [Letta] 0x00107c00: il banner numero i compare dopo 500 + 2000 i ms, col suo suono.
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
    // [Verificato in gioco] le barre della vita si riempiono ([Ipotesi] il passo: almeno 60 punti al secondo).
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
        // [Letto] 0x001a73b0: un tonfo a caso, non più di uno ogni 50 ms.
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

// [Letta] 0x001a2a28.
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
    // In 16:9 nome e livello stanno ai bordi della griglia, senza la classe.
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
    std::string bar = game_.Text("[LIFE_BAR_TEXT]");  // «%d di %d» nella lingua del gioco
    for (const int value : {life, c.max_life}) {
        if (const std::size_t at = bar.find("%d"); at != std::string::npos) bar.replace(at, 2, std::to_string(value));
    }
    text(bar, x + 127, y - 4);

    // Quattro colonne di mana: capienza e contenuto, in scala sulla capienza più alta.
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
        // [Verificato in gioco] la riga scelta è illuminata come negli elenchi.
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

// [Letto] 0x001a2a28: con +0x10c fra 4 e 12 lo stesso bagliore degli incantesimi sulla voce col fuoco, con o senza
// «Altre info»: ritratto (abilità) 120x120, effetto 30x30, oggetto 80x80, resistenza 82x72. [Verificato in gioco].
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

void Battle::SetHint(bool shown) {
    if (!shown) hint_.reset();
    else if (!hint_) {
        const BestMove move = loop_->Hint();
        if (move.score > -10000) hint_ = move;
    }
}

void Battle::DrawHint(Graphics& graphics) const {
    const Uint8 alpha = static_cast<Uint8>(200 + 55 * std::sin(clock_ * 6));
    // Un solo contorno attorno alle due caselle: chiaro fra due scuri, si vede su gemme di ogni colore.
    const SDL_FRect pair{kGridX + static_cast<float>(hint_->x) * kCell, kGridY + static_cast<float>(hint_->y - 1) * kCell,
                         hint_->horizontal ? 2 * kCell : kCell, hint_->horizontal ? kCell : 2 * kCell};
    for (int inset = -2; inset < 8; inset += 2) {
        const bool light = inset >= 0 && inset < 6;
        const float by = static_cast<float>(inset);
        graphics.Frame({pair.x + by, pair.y + by, pair.w - 2 * by, pair.h - 2 * by},
                       light ? SDL_Color{255, 250, 120, alpha} : SDL_Color{0, 0, 0, alpha});
    }
}

void Battle::FollowCursor(const cGameMenu& menu) {
    using Mode = cGameMenu::Mode;
    const auto before = static_cast<Mode>(cursor_mode_);
    const Mode now = menu.mode();
    const char* ring = duel_ && shown_.current == 1 ? "P2" : "";  // porting: gli anelli rossi
    // [Letto] 0x00112970: scelta, annullamento e conferma del bersaglio. Uno scambio riporta lo stato a griglia senza
    // effetti suoi (li avvia lo scambio): lo si riconosce perché ci sono passi da mostrare.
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
        return;  // [Letto] 0x00112970: il fuoco è su un pannello, l'anello sul tabellone sparisce
    }
    const bool mine = shown_.current == 0 || duel_;
    if (mine && Busy()) return;
    DrawRing(graphics, menu.x(), menu.y(), menu.mode() == Mode::Gem || menu.mode() == Mode::Target, !mine, clock_,
             duel_ && shown_.current == 1, wide_);  // porting: nella sfida il secondo giocatore ha l'anello rosso
}

// [Letta] 0x001082a8 e 0x00108030: dissolvenza di mezzo secondo, fermo fino a 3 s, spento a 5 s.
// [Verificato] col primo compagno; i posti successivi sono letti da 0x00107c00.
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
            // Quella sotto il pannello si allunga fin dove arriva la descrizione (nel gioco è più alta di 80).
            const float height = strip[1] > 0 ? std::max(0.4f * strip[2], 20.0f * described.size() + 8) : 0.4f * strip[2];
            piece("bmp_skin_dlgmain", {0, 224, 50, 20}, {x + strip[0], y + strip[1], strip[2], height});
        }
        graphics.Sheet(banner.portrait, {0, 0, 256, 256}, {x + 17, y + 48, 128, 128}, false, alpha);
        piece("bmp_speechbubble", {0, 0, 480, 128}, {x + 128, y + 10, 480, 128});
        // I testi non hanno trasparenza: compaiono a metà dissolvenza.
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

// [Letto] 0x00113a28 e 0x00116fc0: un cerchio di `bmp_resistspell` sul lanciatore che cresce da 257 a 512 punti,
// gira e svanisce in 2 s, con «Incantesimo contrastato» nel colore dell'elemento.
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
    // «I miei incantesimi» sono quelli di chi muove.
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
    // [Letto] 0x00114000: i turni da saltare accanto al segnalino (GameMenu.xml, icon_missturn0 e 1).
    for (int i = 0; i < 2; ++i) {
        if (shown_.missed[i] <= 0) continue;
        graphics.Draw(DrawImage{"img_missturn_" + std::to_string(std::min(shown_.missed[i], 5)), i == 0 ? 56 : 728 + (wide_ ? static_cast<int>(wide::kShift) : 0), 71,
                                120, 32});
    }
    DrawResisted(graphics);
    if (wide_) graphics.SetTransform(1, wide::kCentre);
    DrawCompanions(graphics);
    graphics.SetTransform();
    // [Letta] 0x00114000: il segnalino del turno, un alone (anim_shieldglow) e lo scudo verde o rosso al centro.
    const int side = shown_.current == 1 ? 1 : 0;
    const float left = side == 0 ? 393.0f : 506.0f;
    static const int kGlow[6] = {0, 1, 2, 3, 2, 1};
    const float glow = 216 + 65.0f * static_cast<float>(kGlow[static_cast<int>(clock_ / 0.15) % 6]);
    // In 16:9 sta nello spazio fra il riquadro e la griglia, all'altezza della linea fra la prima e la seconda riga.
    const float marker_x = !wide_ ? left : side == 0 ? 353.0f - 64 : 1013.0f - 64, marker_y = wide_ ? 198.0f - 64 : 72;
    graphics.Sheet("Assets/Skin/Skin_Gems_Grid.png", {glow, 216, 64, 64}, {marker_x, marker_y, 128, 128});
    graphics.Sheet(kBattleMisc, {173 + 33.0f * static_cast<float>(static_cast<int>(clock_ / 0.09) % 9), 33.0f * side, 32, 32},
                   {marker_x + 48, marker_y + 48, 32, 32});
    graphics.Text("font_button", title_.empty() ? game_.Text("[BATTLE]") : title_,
                  wide_ ? 683 : 512, wide_ ? 681 : 618, kTextCenter);
    for (const Floating& text : floating_) {
        const float left = static_cast<float>(text.age / text.life);
        // In 16:9 le scritte del tabellone si ingrandiscono con lui.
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
    // «Altre info» sotto l'elenco scelto (GameMenu.xml: icon_help_ly/ry, str_help_ly/ry).
    const bool right = selected_side_ == 1;
    // I riquadri di aiuto seguono il loro pannello.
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
    // [Letto] 0x00119858 (img_help_gm), sopra la riga scelta; [Letto] 0x0011f2c8: descrizione e dettaglio vanno a capo
    // a due terzi della più lunga delle due (almeno 200, al più mezzo schermo); il riquadro è la riga più lunga più 10.
    const std::string desc = game_.Text("[SPELL_" + code + "_DESC]"), detail = game_.Text("[SPELL_" + code + "_DETL]");
    const int wrap = std::clamp(
        std::max(graphics.Width("font_small", desc), graphics.Width("font_small", detail)) * 2 / 3, 200, 512);
    const std::string help = desc + "\n" + detail;
    int widest = graphics.Width("font_system_dark", SpellName(code));
    for (const std::string& line : graphics.Wrap("font_small", help, wrap)) {
        widest = std::max(widest, graphics.Width("font_small", line));
    }
    const int width = widest + 12;  // HelpBox va a capo a `width - 12`
    // [Letto] 0x00117938: «Ricarica: N turni» fra il nome e la descrizione.
    const Spell* spell = spells_.Find(code);
    const std::string warning = spell && spell->cooldown > 0 && game_.texts
                                    ? game_.texts->FormatInt(spell->cooldown == 1 ? "[COOLDOWN_N1]" : "[COOLDOWN_N2]", spell->cooldown)
                                    : std::string();
    graphics.HelpBox(static_cast<float>(right ? 1024 - 60 - width : 60), 364 + 50.0f * static_cast<float>(selected_slot_),
                     static_cast<float>(width), SpellName(code), help, 2, 32, 26, nullptr, warning);
}

// [Letto] 0x00117938 e 0x00119858, stati 2..9, 0x1e..0x25 e 100..: resistenze, oggetti ed effetti. Il riquadro sta
// sopra la voce (punti dal pannello `pad_gamechar0/1`, x 50 o 835), senza uscire dal margine di 60; il testo va a
// capo come per gli incantesimi ([Letto] 0x0011f2c8).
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

// [Letto] stati 0 e 1: le sette abilità (rosse se ridotte, blu se aumentate rispetto alla base), 305x192 in alto.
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
    Combatant fighter = shown_.fighters[side];  // i gestori possono cambiare chi interrogano
    for (int i = 0; i < 7; ++i) {
        const int top = static_cast<int>(y + kRows[i]);
        graphics.Blit("bmp_charicons", {32.0f * static_cast<float>(i), 0, 32, 32}, {x + 5, y + kRows[i] + 5, 18, 18});
        graphics.Text("font_small", game_.Text(kNames[i]), static_cast<int>(x) + 31, top);
        const int base = fighter.skills[static_cast<std::size_t>(i)], now = Skill(fighter, i);
        graphics.Text(now < base ? "font_small_red" : now > base ? "font_small_blue" : "font_small", std::to_string(now),
                      static_cast<int>(x) + 249, top);
    }
}

// «Vince il giocatore N» con i guadagni dei due ([Verificato] in gioco: la stessa finestra della vittoria).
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

// Una battaglia in più, anche contro quel mostro: battaglie nei 16 bit bassi della voce, vittorie negli alti.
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

// I nomi dei record sono UTF-16 (solo il piano di base: bastano le lingue del gioco).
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
    // [Da chiarire] il contatore +0x30 dei turni: nessuno scrittore trovato, resta 0.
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
