// The map is drawn by MapView; place menu and dialogue window are simplified ([Hypothesis] or [Planned] where stated).
#include "Campaign.hpp"
#include "WideLayout.hpp"
#include "Language.hpp"

#include <algorithm>
#include <utility>
#include <cmath>

#include "BinaryXml.hpp"
#include "CityMenu.hpp"
#include "RuneKeeper.hpp"
#include "menus/cConversationMenu.hpp"
#include "menus/cMapMenu.hpp"
#include "menus/cMessageMenu.hpp"
#include "menus/cNoticeMenus.hpp"
#include "Quests.hpp"

namespace wargstone::port {

namespace {

constexpr float kScreenWidth = 1024, kScreenHeight = 768;
constexpr double kWalkSpeed = 120;  // points per second ([Read] 0x0016c4c8)

std::string Slashes(std::string path) {
    std::replace(path.begin(), path.end(), '\\', '/');
    return path;
}

}  // namespace

Campaign::Campaign(Program program) : program_(std::move(program)), stack_(program_.stack), view_(program_.data) {
    const std::filesystem::path assets = program_.data / "pak/Assets";
    std::error_code error;
    rumors_ = LoadRumors((assets / "Rumors").string());
    for (const auto& entry : std::filesystem::directory_iterator(assets / "Quests", error)) {
        if (entry.path().extension() != ".xml") continue;
        if (auto quest = LoadQuestData(entry.path().string())) quests_[quest->code] = *quest;
    }
    encounters_ = LoadEncounters((assets / "Encounters").string());
    items_ = LoadItemTable((assets / "Items").string());
}

std::vector<std::string> Campaign::ActiveQuests(const SaveHero& hero) const {
    std::vector<std::string> codes;
    for (const SaveBytes<8>& entry : hero.active_quests) codes.emplace_back(entry.begin(), entry.begin() + 4);
    return codes;
}

void Campaign::Start(int hero) {
    quest_focus_ = -1;
    if (hero < 0 || hero >= static_cast<int>(program_.game.heroes.size())) return;
    hero_ = hero;
    if (!program_.map.places.count(Hero().location)) Hero().location = "CBAR";  // [Hypothesis] hero without position
    // The heroes created before the port recorded the starting city receive it here (0x001888c0 → 0x0018c1c0).
    const auto profession = program_.game.professions.find(Hero().profession);
    if (profession != program_.game.professions.end()) {
        const std::string& city = profession->second.start_city;
        SaveBytes<12> home{};
        std::copy_n(city.begin(), std::min<std::size_t>(city.size(), 4), home.begin());
        auto& places = Hero().places;
        if (!city.empty() && std::none_of(places.begin(), places.end(), [&](const SaveBytes<12>& place) {
                return std::equal(home.begin(), home.begin() + 4, place.begin());
            })) {
            home[4] = home[6] = home[7] = 1;
            places.push_back(home);
        }
    }
    order_ = ActiveQuests(Hero());
    UpdateProgress();
    pointed_ = Hero().location;
    view_.Open(program_.map, pointed_);
    marked_ = false;
    angle_ = 3.14159265f;
    quest_.reset();
    journey_.reset();
    road_.reset();
    entered_.clear();
    walk_ = 1;
    meeting_ = false;
    stack_.Open(std::make_unique<cMapMenu>(hero));
    // [Hypothesis] the introduction goes to the hero who has not done anything yet.
    if (Hero().quests.empty() && Hero().active_quests.empty()) PlayScene("Assets/CutScenes/Chap1_Intro.xml");
}

void Campaign::Resume() {
    if (!active()) return;
    ShowArrows(-1);
    order_ = ActiveQuests(Hero());
    UpdateProgress();
    marked_ = false;
    stack_.Open(std::make_unique<cMapMenu>(hero_));
    Point(pointed_);
}

void Campaign::Stop() {
    hero_ = -1;
    intro_then_ = nullptr;
    quest_focus_ = -1;
    quest_.reset();
    journey_.reset();
    road_.reset();
    scene_.reset();
    DropScene();
    entered_.clear();
}

void Campaign::DropScene() {
    if (slides_ && program_.voice) program_.voice({});
    slides_.reset();
}

QuestContext Campaign::Context(int hero) const {
    const SaveHero& saved = program_.game.heroes.at(static_cast<std::size_t>(hero));
    QuestContext context;
    context.texts = &program_.texts;
    context.tutorials = program_.game.tutorials;
    context.script_dir = (program_.data / "lua_src/Assets").generic_string();
    context.encounters = encounters_;
    context.items = items_;
    context.seed = static_cast<unsigned>(saved.date * 31 + saved.battles + 1);
    const auto profession = program_.game.professions.find(saved.profession);
    if (profession != program_.game.professions.end()) context.profession = profession->second;
    return context;
}

std::unique_ptr<QuestHost> Campaign::Spare(const std::string& code, int hero) {
    program_.texts.Load((program_.data / ("pak/" + LanguageFolder() + "/Quests") / (code + "_Text.xml")).string());
    SaveHero& saved = program_.game.heroes.at(static_cast<std::size_t>(hero));
    auto host = std::make_unique<QuestHost>(saved, Context(hero));
    if (!host->Load(code, (program_.data / "lua_src/Assets/Quests" / (code + ".lua")).generic_string())) {
        SDL_Log("quest %s: %s", code.c_str(), host->error().c_str());
        return nullptr;
    }
    return host;
}

// [Read] 0x00187cd0: the `QUEST_SAVE_INT` values of all the quests in progress are in a single stream, in a row; each
// OnLoad reads as many as that quest needs (not just one: `Q0Q0` saves two).
std::unique_ptr<QuestHost> Campaign::Host(const std::string& code, int hero) {
    auto host = Spare(code, hero);
    if (!host || code == fresh_) return host;
    SaveHero& saved = program_.game.heroes.at(static_cast<std::size_t>(hero));
    const std::vector<std::string> codes = ActiveQuests(saved);
    const auto stream = ReadQuestState(saved, saved.quest_state.size());
    std::size_t cursor = 0;
    for (const std::string& other : codes) {
        if (other == code) {
            host->Restore(stream, cursor);
            break;
        }
        // The quests before this one are loaded idle, only to know how many values they take.
        if (const auto skipped = Spare(other, hero)) {
            skipped->Restore(stream, cursor);
        } else {
            ++cursor;
        }
    }
    return host;
}

// Rewrites the stream: `host` is quest `code` already in memory (or none: it is loaded separately); with `keep` false
// its values are removed, because completed or abandoned.
void Campaign::Rebuild(const std::string& code, QuestHost* host, bool keep) {
    const auto old = ReadQuestState(Hero(), Hero().quest_state.size());
    std::vector<std::int32_t> values;
    std::size_t cursor = 0;
    for (const std::string& other : order_) {
        std::unique_ptr<QuestHost> spare;
        QuestHost* current = nullptr;
        if (other == code && host) {
            cursor += host->consumed();  // before OnSave, which updates it
            current = host;
        } else if ((spare = Spare(other, hero_))) {
            spare->Restore(old, cursor);
            current = spare.get();
        } else {
            if (cursor < old.size()) values.push_back(old[cursor++]);
            continue;
        }
        if (other == code && !keep) continue;
        const std::vector<int> saved = current->State();
        values.insert(values.end(), saved.begin(), saved.end());
    }
    if (!WriteQuestState(Hero(), values)) SDL_Log("quest state not saved (%s)", code.c_str());
}

// The value of a quest still in progress goes back to its place; that of a completed one is removed.
void Campaign::StoreState(QuestHost& host, const std::string& code) {
    if (std::find(order_.begin(), order_.end(), code) == order_.end()) return;
    const std::vector<std::string> codes = ActiveQuests(Hero());
    const bool active = std::find(codes.begin(), codes.end(), code) != codes.end();
    Rebuild(code, &host, active);
    if (!active) order_.erase(std::find(order_.begin(), order_.end(), code));
}

void Campaign::DropState(const std::string& code) {
    const auto found = std::find(order_.begin(), order_.end(), code);
    if (found == order_.end()) return;
    Rebuild(code, nullptr, false);
    order_.erase(std::find(order_.begin(), order_.end(), code));
}

void Campaign::Run(const std::string& code, const std::function<void(QuestHost&)>& event) {
    quest_ = Host(code, hero_);
    if (!quest_) return;
    quest_code_ = code;
    location_ = Hero().location;
    event(*quest_);
}

QuestStatus Campaign::Status(int hero, const std::string& quest) {
    QuestStatus status;
    if (auto host = Host(quest, hero)) {
        status.progress = program_.game.Text(host->ProgressText());
        status.percentage = host->Percentage();
        status.difficulty = host->Difficulty();
    }
    return status;
}

std::vector<PlaceQuest> Campaign::QuestActions(int hero, const std::string& place) {
    std::vector<PlaceQuest> found;
    for (const std::string& code : ActiveQuests(program_.game.heroes.at(static_cast<std::size_t>(hero)))) {
        if (auto host = Host(code, hero)) {
            const std::string action = host->Action(place);
            if (!action.empty()) found.push_back({code, action});
        }
    }
    return found;
}

// [Read] 0x00193610: after every event the OnQueryPercentage percentages go back into the sheet (16 bit).
void Campaign::UpdateProgress() {
    const std::vector<std::string> codes = ActiveQuests(Hero());
    for (std::size_t i = 0; i < codes.size(); ++i) {
        auto host = Host(codes[i], hero_);
        if (!host) continue;
        const int percentage = host->Percentage();
        Hero().active_quests[i][4] = static_cast<std::uint8_t>(percentage & 0xff);
        Hero().active_quests[i][5] = static_cast<std::uint8_t>(percentage >> 8 & 0xff);
    }
}

// [Read] 0x001d9550: the signal of a city, with its precedence, and the places with a quest step.
void Campaign::Mark() {
    marked_ = true;
    marks_ = {};
    const SaveHero& hero = Hero();
    for (const auto& [code, place] : program_.map.places) {
        if (place.kind != PlaceKind::City || !PlaceVisible(hero, program_.map, code)) continue;
        bool closed = false;
        for (const SaveBytes<12>& entry : hero.places) {
            if (std::string(entry.begin(), entry.begin() + 4) == code) closed = entry[6] == 3;
        }
        if (closed) continue;
        MapMarker marker = MapMarker::None;
        for (const auto& [quest_code, quest] : quests_) {
            if (!QuestAvailable(quest, hero, code, true)) continue;
            if (hero.level < quest.min_level) {
                if (marker == MapMarker::None) marker = MapMarker::Locked;
            } else if (QuestDone(hero, quest_code) > 0) {
                if (marker == MapMarker::None || marker == MapMarker::Locked) marker = MapMarker::Again;
            } else if (quest.important) {
                marker = MapMarker::Main;
                break;
            } else {
                marker = MapMarker::Side;
            }
        }
        if (marker == MapMarker::None && !RumorsAt(hero, rumors_, program_.map, code).empty()) marker = MapMarker::Rumor;
        marks_.cities[code] = marker;
    }
    for (const std::string& code : ActiveQuests(hero)) {
        auto host = Host(code, hero_);
        if (!host) continue;
        for (const auto& [place, data] : program_.map.places) {
            if (PlaceVisible(hero, program_.map, place) && !host->Action(place).empty()) marks_.targets.insert(place);
        }
    }
}

bool Campaign::Handle(const MenuRequest& request) {
    using Kind = MenuRequest::Kind;
    if (request.kind == Kind::StartQuest) {
        stack_.Close("SinglePlayerMenu");
        Start(request.hero);
        return true;
    }
    if (!active()) return false;
    switch (request.kind) {
        case Kind::Travel: Travel(request.screen); return true;
        case Kind::Siege: Siege(request.screen); return true;
        case Kind::SeekRune: SeekRune(request.screen); return true;
        case Kind::QuestAccepted: {
            // The new quest is the last and does not have values in the stream yet: it starts from OnBegin, then is
            // saved at once (before, if the battle was abandoned, the value was lost).
            order_.push_back(request.screen);
            fresh_ = request.screen;
            marked_ = false;
            Run(request.screen, [](QuestHost& host) { host.Begin(); });
            if (quest_) StoreState(*quest_, request.screen);
            fresh_.clear();
            return true;
        }
        case Kind::QuestAbandoned: DropState(request.screen); program_.save(); marked_ = false; return true;
        case Kind::QuestStep:
            Run(request.quest, [&request](QuestHost& found) { found.Execute(request.screen); });
            return true;
        default: return false;
    }
}

void Campaign::Travel(const std::string& destination) {
    if (journey_) return;
    // [Read] 0x00135690: a city that is not yours above the hero's level is refused with a notice.
    const auto target = program_.map.places.find(destination);
    if (target != program_.map.places.end() && target->second.kind == PlaceKind::City &&
        Hero().level < target->second.level) {
        const bool owned = std::any_of(Hero().places.begin(), Hero().places.end(), [&destination](const auto& entry) {
            return entry[4] != 0 && std::string(entry.begin(), entry.begin() + 4) == destination;
        });
        if (!owned) {
            stack_.Open(std::make_unique<cMessageMenu>("[CITY_" + destination + "_NAME]", "[CITYTOOHIGH]"));
            return;
        }
    }
    road_ = std::make_unique<QuestHost>(Hero(), Context(hero_));
    int speed = 0;
    const SaveHero& hero = Hero();
    if (hero.mount >= 0 && hero.mount < static_cast<int>(hero.mounts.size())) {
        const auto mount = LoadMonsterData(
            (program_.data / "pak/Assets/Monsters" / (hero.mounts[static_cast<std::size_t>(hero.mount)].code + ".xml"))
                .string());
        if (mount) speed = mount->mount.speed;
    }
    journey_ = std::make_unique<Journey>(*road_, program_.map, destination, speed);
    if (!journey_->valid()) {
        journey_.reset();
        road_.reset();
        return;  // [Read] 0x0016bf50: without a path nothing happens, no notice

    }
    const MapPlace& from = program_.map.places.at(hero.location);
    x0_ = x1_ = static_cast<float>(from.x);
    y0_ = y1_ = static_cast<float>(from.y);
    walk_ = 1;
}

// Orientation (clockwise, from north) and duration of the leg just started.
void Campaign::Head() {
    const float dx = x1_ - x0_, dy = y1_ - y0_;
    if (dx != 0 || dy != 0) angle_ = std::atan2(dx, -dy);
    if (angle_ < 0) angle_ += 6.2831853f;
    leg_seconds_ = std::max(0.02, std::hypot(dx, dy) / kWalkSpeed);
}

// The next stop: either mid-leg with an encounter, or arrival at a place.
void Campaign::Walk() {
    const std::size_t before = Hero().active_quests.size();
    const Journey::Step step = journey_->Next();
    x0_ = x1_;
    y0_ = y1_;
    walk_ = 0;
    if (step.event == Journey::Event::Done) {
        walk_ = 1;
        journey_.reset();
        road_.reset();
        pointed_ = Hero().location;
        angle_ = 3.14159265f;
        view_.Open(program_.map, pointed_);
        marked_ = false;
        program_.save();
        return;
    }
    if (step.event == Journey::Event::Encounter) {
        // Halfway to the next place of the path.
        const auto& path = journey_->path();
        const auto here = std::find(path.begin(), path.end(), Hero().location);
        const std::string next = here == path.end() ? path.front()
                                 : here + 1 == path.end() ? *here : *(here + 1);
        const MapPlace& to = program_.map.places.at(next);
        x1_ = (x0_ + static_cast<float>(to.x)) / 2;
        y1_ = (y0_ + static_cast<float>(to.y)) / 2;
        meeting_ = true;
        Head();
        return;
    }
    const MapPlace& to = program_.map.places.at(step.place);
    x1_ = static_cast<float>(to.x);
    y1_ = static_cast<float>(to.y);
    Head();
    for (const std::string& code : ActiveQuests(Hero())) entered_.push_back(code);
    // [Read] 0x0018de18: income matured and rebellion; 0x0016bc20: income collected.
    const auto city = [this](const std::string& code) { return program_.game.Text("[CITY_" + code + "_NAME]"); };
    const auto filled = [this](const std::string& key, const std::string& mark, const std::string& value) {
        std::string text = program_.game.Text(key);
        if (const std::size_t at = text.find(mark); at != std::string::npos) text.replace(at, mark.size(), value);
        return text;
    };
    for (const std::string& code : step.accrued) view_.Notify("Arrive", code);
    if (step.income > 0) {
        view_.Notify("Arrive", step.place, filled("[PLUSNGOLD]", "%d", std::to_string(step.income)), "font_msg_orange");
    }
    if (!step.revolt.empty()) {
        view_.Notify("Rebellion", step.revolt, filled("[REBELLIONINCITY]", "%s", city(step.revolt)), "font_msg_red");
    }
    if (program_.sound) {
        if (!step.accrued.empty()) program_.sound("snd_gold");
        if (!step.revolt.empty()) program_.sound("snd_rebellion");
        if (step.income > 0) program_.sound("snd_buy");
    }
    if (before && !step.revolt.empty()) SDL_Log("rebellion in %s", step.revolt.c_str());
    if (!step.revolt.empty()) {
        // The message arrives two seconds after the particle.
        revolt_ = step.revolt;
        revolt_wait_ = 2;
    }
}

void Campaign::Meet() {
    meeting_ = false;
    Meet(road_->encounter_monster(), road_->encounter_scale());
}

void Campaign::SetExperience(int value) {
    if (active()) Hero().xp = value;
}

void Campaign::ToggleEncounter(const std::string& code) {
    if (!active() || code.size() != 4) return;
    auto& list = Hero().encounters;
    const auto found = std::find_if(list.begin(), list.end(),
                                    [&code](const auto& entry) { return std::equal(code.begin(), code.end(), entry.begin()); });
    if (found != list.end()) {
        RemoveEncounter(Hero(), code);
    } else {
        AddEncounter(Hero(), code);
    }
}

void Campaign::Meet(const std::string& monster, bool scale) {
    const auto data = LoadMonsterData((program_.data / "pak/Assets/Monsters" / (monster + ".xml")).string());
    if (!data) {
        if (journey_) journey_->Resolve(true);
        return;
    }
    const int level = scale ? std::max(data->base_level, Hero().level) : data->base_level;
    const bool capturable = Hero().CanCapture(*data);
    Intro([this, monster, level, capturable] { stack_.Open(std::make_unique<cMonsterInfoMenu>(
        hero_, cMonsterInfoMenu::Setup{cMonsterInfoMenu::Source::Encounter, monster, "", capturable, level},
        [this, monster, level](cMonsterInfoMenu::Choice choice) {
            using Choice = cMonsterInfoMenu::Choice;
            if (choice == Choice::Capture) {
                // [Hypothesis] captured or not, the fight is passed only if the trial succeeds.
                program_.capture(hero_, monster, [this](bool won) {
                    if (journey_) journey_->Resolve(won);
                });
            } else if (choice == Choice::Avoid) {
                if (journey_) journey_->Resolve(true);
            } else if (choice == Choice::Fight) {
                program_.fight(hero_, monster,
                               [monster, level](BattleSetup& setup) { return setup.Monster(monster, level); }, "",
                               [this](bool won) {
                                   if (journey_) journey_->Resolve(won);
                               },
                               "[ENCOUNTER]");
            } else if (journey_) {
                journey_->Resolve(false);
            }
        })); });
}

void Campaign::Siege(const std::string& city) {
    const WorldMap& map = program_.map;
    program_.fight(
        hero_, "MCIT", [&map, city](BattleSetup& setup) { return CityDefenders(setup, map, city); },
        program_.game.Text("[CITY_" + city + "_NAME]"), [this, city](bool won) {
            ResolveSiege(Hero(), city, won);
            program_.save();
        }, "[SIEGE]");
}

void Campaign::PlayScene(const std::string& file) {
    auto slides = std::make_unique<Scene>();
    if (slides->Load(program_.data, file)) slides_ = std::move(slides);
    else SDL_Log("scene not read: %s", file.c_str());
}

void Campaign::Teleport(const std::string& place) {
    const auto found = program_.map.places.find(place);
    if (!active() || found == program_.map.places.end()) return;
    Hero().location = place;
    x0_ = x1_ = static_cast<float>(found->second.x);
    y0_ = y1_ = static_cast<float>(found->second.y);
    walk_ = 1;
    view_.Open(program_.map, place);
    marked_ = false;
    Point(place);
}

void Campaign::SeekRune(const std::string& place) {
    if (!program_.game.rune_sites) return;
    const RuneSite* site = RuneToSeek(Hero(), *program_.game.rune_sites, place);
    if (!site) return;
    const RuneSite found = *site;
    Intro([this, found] { stack_.Open(std::make_unique<cMonsterInfoMenu>(
        hero_, cMonsterInfoMenu::Setup{cMonsterInfoMenu::Source::RuneKeeper, found.guard, "", false, found.level},
        [this, found](cMonsterInfoMenu::Choice choice) {
            if (choice != cMonsterInfoMenu::Choice::Fight) return;
            program_.fight(
                hero_, found.guard,
                [found](BattleSetup& setup) { return RuneKeeper(setup, found); }, program_.game.Text("[RUNEKEEPER]"),
                [this, found](bool won) {
                    if (!won || !WinRune(Hero(), found.rune)) return;
                    program_.save();
                    stack_.Open(std::make_unique<cMessageMenu>("[CAPTURERUNE]", "[RUNE_SUCCESS]"));
                },
                "[CAPTURERUNE]");
        })); });
}

void Campaign::Converse(const QuestRequest& request) {
    const std::filesystem::path file = program_.data / "pak" / Slashes(request.file);
    const auto document = LoadBinaryXml(file.string());
    auto conversation = std::make_unique<cConversation>();
    if (!document || !conversation->Load(*document)) {
        SDL_Log("dialogue not read: %s", request.file.c_str());
        return;
    }
    program_.texts.Load(
        (program_.data / ("pak/" + LanguageFolder() + "/Conversations") / (file.stem().string() + "_Text.xml")).string());
    bool female = false;
    const auto profession = program_.game.professions.find(Hero().profession);
    if (profession != program_.game.professions.end()) female = profession->second.Female(Hero().portrait_variant);
    scene_ = std::make_unique<cConversation>(*conversation);
    scene_place_ = request.location.empty() ? Hero().location : request.location;
    stack_.Open(std::make_unique<cConversationMenu>(
        *conversation, !female, true,
        [this](const std::string&, const std::string& function) {
            if (!quest_) return;
            quest_->Callback(function);
            StoreState(*quest_, quest_code_);
        },
        [this] { scene_.reset(); }));
}

void Campaign::Serve(const QuestRequest& request) {
    // The value is saved before every request: a battle or a dialogue left halfway do not make it lost.
    if (quest_) StoreState(*quest_, quest_code_);
    const auto call = [this](const std::string& function) {
        if (quest_ && !function.empty()) quest_->Callback(function);
    };
    switch (request.kind) {
        case QuestRequestKind::Conversation: Converse(request); break;
        case QuestRequestKind::Battle: {
            const auto quest = quests_.find(quest_code_);
            if (quest == quests_.end() || request.battle >= static_cast<int>(quest->second.battles.size())) break;
            const QuestBattle battle = quest->second.battles[static_cast<std::size_t>(request.battle)];
            const int level = Hero().level;
            const bool scale = request.scale;
            const auto monster = LoadMonsterData(
                (program_.data / "pak/Assets/Monsters" / (battle.monster + ".xml")).string());
            const bool capturable = request.capture && monster && Hero().CanCapture(*monster);
            const std::string title = quest->second.name_tag;  // [Verified in game] below the board
            const auto finish = [this](bool won) {
                if (!quest_) return;
                quest_->CompleteAction(location_, won);
                // [Verified in game] the percentage is already updated under the message that follows.
                StoreState(*quest_, quest_code_);
                UpdateProgress();
            };
            const std::string name = battle.name_tag.empty() ? "" : program_.game.Text(battle.name_tag);
            const auto opponent = [battle, level, scale](BattleSetup& setup) {
                return QuestOpponent(setup, battle, level, scale);
            };
            // [Verified in game] the written battle of a lesson starts at once, without the enemy's sheet.
            if (!request.script.table.empty()) {
                program_.lesson(request.script, (program_.data / "lua_src/Assets/Quests" / (quest_code_ + ".lua")).generic_string());
                program_.fight(hero_, battle.monster, opponent, name, finish, title);
                break;
            }
            // [Verified in game] before the fight there is the enemy's sheet (0x00139358); "Cancel" calls
            // OnCancelAction (0x00139740). [Hypothesis] the crest before the sheet, as for the encounters.
            Intro([this, battle, level, capturable, title, finish, opponent, name] {
                stack_.Open(std::make_unique<cMonsterInfoMenu>(
                    hero_,
                    cMonsterInfoMenu::Setup{cMonsterInfoMenu::Source::Quest, battle.monster, "", capturable, level,
                                            battle.name_tag},
                    [this, battle, title, finish, opponent, name](cMonsterInfoMenu::Choice choice) {
                        using Choice = cMonsterInfoMenu::Choice;
                        if (choice == Choice::Capture) {
                            program_.capture(hero_, battle.monster, finish);  // [Hypothesis] like a victory
                        } else if (choice == Choice::Fight) {
                            program_.fight(hero_, battle.monster, opponent, name, finish, title);
                        } else if (quest_) {
                            quest_->CancelAction(location_);
                        }
                    }));
            });
            break;
        }
        case QuestRequestKind::Message:
            stack_.Open(std::make_unique<cMessageMenu>(
                request.title, request.text, [call, function = request.callback] { call(function); },
                "QuestMessageMenu"));
            break;
        case QuestRequestKind::RewardMenu: {
            // [Read] 0x00141828: one line for gold, experience, awards and items, in the game's language.
            const auto plus = [this](const char* key, int value) {
                std::string text = program_.game.Text(key);
                if (const std::size_t at = text.find("%d"); at != std::string::npos) text.replace(at, 2, std::to_string(value));
                return text;
            };
            std::vector<RewardRow> rows;
            using Kind = RewardRow::Kind;
            for (const QuestReward& reward : quest_->rewards()) {
                const std::string& code = reward.code;
                if (reward.kind == QuestReward::Kind::Gold && quest_->reward_gold() > 0) {
                    rows.push_back({Kind::Gold, "", plus("[PLUSNGOLD]", quest_->reward_gold())});
                } else if (reward.kind == QuestReward::Kind::Experience && quest_->reward_xp() > 0) {
                    rows.push_back({Kind::Experience, "", plus("[PLUSNXP]", quest_->reward_xp())});
                } else if (reward.kind == QuestReward::Kind::Award) {
                    rows.push_back({Kind::Award, code, program_.game.Text("[AWARD_" + code + "_NAME]")});
                } else if (reward.kind == QuestReward::Kind::Item) {
                    rows.push_back({Kind::Item, code, program_.game.Text("[ITEM_" + code + "_NAME]")});
                }
            }
            stack_.Open(std::make_unique<cQuestRewardMenu>(
                request.title, request.text, rows, [call, function = request.callback] { call(function); }));
            break;
        }
        case QuestRequestKind::CompanionMessage:
            stack_.Open(std::make_unique<cMessageMenu>("[COMP_" + request.companion + "_NAME]",
                                                       "[COMP_" + request.companion + "_DESC]",
                                                       std::function<void()>{}, "QuestMessageMenu"));
            break;
        case QuestRequestKind::Move:
            Hero().location = request.location;
            pointed_ = request.location;
            view_.Open(program_.map, pointed_);
            break;
        case QuestRequestKind::Cutscene: PlayScene(request.file); break;
        case QuestRequestKind::Tutorial:
            // The lessons (`Quest_T1b`, `Quest_T2b`) complete the quest when they close: if the hint no longer appears,
            // it is completed at once.
            if (program_.tutorial(request.text)) {
                // Port: the hint stops the quest as long as it stays open; closing the game meanwhile lost everything
                // the dialogue had just done.
                if (quest_->requests().empty()) program_.save();
            } else if (request.text == "Quest_T1b" || request.text == "Quest_T2b") {
                quest_->Complete(quest_code_);
            }
            break;
        case QuestRequestKind::Credits: stack_.Open(std::make_unique<cCreditsMenu>(true)); break;
    }
}

void Campaign::CompleteQuest(const std::string& code) {
    if (quest_ && code == quest_code_) quest_->Complete(code);
}

void Campaign::Pump() {
    if (program_.tutorial_visible()) return;
    if (quest_) {
        if (!quest_->requests().empty()) {
            const QuestRequest request = quest_->requests().front();
            quest_->requests().pop_front();
            Serve(request);
            return;
        }
        if (quest_->ResumePart()) return;
        if (!quest_->error().empty()) SDL_Log("quest %s: %s", quest_code_.c_str(), quest_->error().c_str());
        // [Read] 0x00193908: the voice of the completed quest.
        if (quest_->completed() && program_.sound) program_.sound("snd_voice_questcomplete");
        StoreState(*quest_, quest_code_);
        quest_.reset();
        UpdateProgress();
        marked_ = false;
        program_.save();
        return;
    }
    if (!entered_.empty()) {
        const std::string code = entered_.front();
        entered_.pop_front();
        Run(code, [](QuestHost& host) { host.EnterLocation(host.hero().location); });
        return;
    }
    if (meeting_) {
        Meet();
        return;
    }
    if (journey_) Walk();
}

void Campaign::Update(double seconds) {
    if (!active()) return;
    if (slides_) {
        slides_->Update(seconds);
        std::string voice;
        if (slides_->VoiceDue(voice) && program_.voice) program_.voice(voice);
        if (slides_->Finished()) slides_.reset();
        return;
    }
    if (!marked_) Mark();
    view_.Advance(seconds, Hero(), program_.map, marks_);
    for (const std::string& tag : view_.TakeSounds()) {
        if (program_.sound) program_.sound(tag);
    }
    if (intro_then_) {
        intro_time_ += seconds;
        if (intro_time_ < 2.4) return;
        std::exchange(intro_then_, nullptr)();
    }
    if (!revolt_.empty() && (revolt_wait_ -= seconds) <= 0) {
        stack_.Open(std::make_unique<cMessageMenu>("[REBELLION]", "[REBELLION_DESC]"));
        if (Widget* text = stack_.Top() ? stack_.Top()->Layout().Find("str_message") : nullptr) {
            if (const std::size_t found = text->text.find("%s"); found != std::string::npos) {
                text->text.replace(found, 2, program_.game.Text("[CITY_" + revolt_ + "_NAME]"));
            }
        }
        revolt_.clear();
    }
    cSageMenu* top = stack_.Top();
    if (auto* talk = dynamic_cast<cConversationMenu*>(top)) talk->Update(seconds);
    const bool on_map = top && top->Name() == "MapMenu";
    if (journey_) {
        view_.Follow(x0_ + (x1_ - x0_) * static_cast<float>(walk_), y0_ + (y1_ - y0_) * static_cast<float>(walk_));
    } else if (on_map && !quest_ && quest_focus_ < 0) {
        view_.Steer(seconds, steer_x_, steer_y_, Hero(), program_.map);
        const std::string hovered = view_.Hovered(Hero(), program_.map);
        const std::string& pointed = hovered.empty() ? Hero().location : hovered;
        if (pointed != pointed_) Point(std::string(pointed));
    }
    if (walk_ < 1) {
        walk_ = std::min(1.0, walk_ + seconds / leg_seconds_);
        return;
    }
    if (on_map) Pump();
}

std::string Campaign::PlaceName(const std::string& code) const {
    const char* kind = code.empty() || code[0] == 'C' ? "CITY_" : code[0] == 'W' ? "WAYPOINT_" : "RUIN_";
    return program_.game.Text("[" + std::string(kind) + code + "_NAME]");
}

void Campaign::Point(const std::string& place) {
    pointed_ = place;
    stack_.Run([&place](cSageMenu& menu) {
        if (auto* map = dynamic_cast<cMapMenu*>(&menu)) map->Point(place);
    });
}

bool Campaign::Key(const std::string& key) {
    cSageMenu* top = stack_.Top();
    if (!active() || !top) return false;
    if (intro_then_) return true;  // the crest is not skipped [Hypothesis]
    if (slides_) {
        if (key == "a" || key == "b" || key == "start") DropScene();
        return true;
    }
    if (dynamic_cast<cConversationMenu*>(top)) {
        if (key == "a") {
            stack_.Run([](cSageMenu& menu) { static_cast<cConversationMenu&>(menu).Advance(); });
        } else if (key == "b" || key == "start") {
            stack_.Run([](cSageMenu& menu) { menu.OnCommand(10); });
        }
        return true;
    }
    // [Verified in game by the user] circle (`y`) closes the place menu, like triangle (`b`).
    if (auto* popup = dynamic_cast<cCampaignPopupMenu*>(top)) {
        const int count = static_cast<int>(popup->Entries().size());
        if (count == 0) return true;
        if (key == "up") popup_choice_ = (popup_choice_ + count - 1) % count;
        if (key == "down") popup_choice_ = (popup_choice_ + 1) % count;
        if (key == "a" || key == "b" || key == "y") {
            const int chosen = key == "a" ? popup_choice_ : count - 1;
            popup_choice_ = 0;
            stack_.Run([chosen](cSageMenu& menu) { menu.OnCommand(chosen); });
        }
        return true;
    }
    if (dynamic_cast<cMapMenu*>(top)) {
        if (journey_ || quest_ || walk_ < 1) return key != "start";  // while travelling you can only pause
        // [Read] 0x001337f0: R1 turns the quest mode on and off (cursor still and arrows).
        if (key == "right_bumper") {
            ShowArrows(quest_focus_ < 0 ? 0 : -1);
        } else if (quest_focus_ >= 0 && (key == "up" || key == "down")) {
            // [Hypothesis] up and down choose the quest (tried in the game only with one).
            const int count = static_cast<int>(Hero().active_quests.size());
            if (count > 0) ShowArrows((quest_focus_ + (key == "up" ? count - 1 : 1)) % count);
        } else if (quest_focus_ >= 0 && key == "a") {
            const int slot = quest_focus_;
            ShowArrows(-1);
            stack_.Run([slot](cSageMenu& menu) { menu.OnCommand(20 + slot); });
        } else if (quest_focus_ >= 0 && key == "b") {
            ShowArrows(-1);  // [Hypothesis]
        } else if (key == "left" || key == "right" || key == "up" || key == "down") {
            // The cursor moves with the push held (Steer), not in steps.
        } else if (key == "a") {
            popup_choice_ = 0;
            const std::string place = view_.Hovered(Hero(), program_.map);
            if (!place.empty()) {
                stack_.Run([&place](cSageMenu& menu) { static_cast<cMapMenu&>(menu).Choose(place); });
            }
        } else {
            return false;
        }
        return true;
    }
    return false;
}

// [Read] 0x00137b60: an angle (from north, clockwise) for every quest goal farther than 40 points.
void Campaign::ShowArrows(int focus) {
    quest_focus_ = focus;
    arrows_.clear();
    if (focus < 0) return;
    const std::vector<std::string> codes = ActiveQuests(Hero());
    if (focus >= static_cast<int>(codes.size())) return;
    auto host = Host(codes[static_cast<std::size_t>(focus)], hero_);
    const auto here = program_.map.places.find(Hero().location);
    if (!host || here == program_.map.places.end()) return;
    for (const auto& [code, place] : program_.map.places) {
        const int dx = place.x - here->second.x, dy = place.y - here->second.y;
        if (std::max(std::abs(dx), std::abs(dy)) <= 40 || host->Action(code).empty()) continue;
        arrows_.push_back(std::atan2(static_cast<float>(dx), static_cast<float>(-dy)));
    }
}

void Campaign::Intro(std::function<void()> then) {
    intro_then_ = std::move(then);
    intro_time_ = 0;
    if (program_.sound) program_.sound("snd_battle");  // [Read] 0x001ae330
}

// [Read] 0x001aef90 and 0x001af740: the shield rises, the two axes arrive spinning, the skull descends; crops of
// CombatEffectBits around the hero's figure.
void Campaign::DrawIntro(Graphics& graphics) {
    if (!intro_then_) return;
    const auto place = program_.map.places.find(Hero().location);
    if (place == program_.map.places.end()) return;
    const SDL_FPoint at = journey_ ? view_.Screen(x0_ + (x1_ - x0_) * static_cast<float>(walk_),
                                                  y0_ + (y1_ - y0_) * static_cast<float>(walk_))
                                   : view_.Screen(static_cast<float>(place->second.x),
                                                  static_cast<float>(place->second.y));
    const float ms = static_cast<float>(intro_time_ * 1000);
    const auto part = [ms](float start, float length) { return std::clamp((ms - start) / length, 0.0f, 1.0f); };
    const auto curve = [](float a, float b, float c, float t) {
        return (1 - t) * (1 - t) * a + 2 * (1 - t) * t * b + t * t * c;
    };
    const auto draw = [&](SDL_FRect source, float x, float y, float alpha, float angle) {
        graphics.Sheet("Assets/Graphics/CombatEffectBits.png", source, {at.x + x, at.y + y, source.w, source.h}, false,
                       alpha, angle * 180.0 / 3.14159265);
    };
    const float shield = part(0, 400);
    draw({320, 116, 150, 210}, -75, -56 - 50 * shield, shield, 0);
    // The game's angle is counterclockwise.
    for (int side = 0; side < 2 && ms >= 400 + 400 * side; ++side) {
        const float t = part(400 + 400.0f * side, 400), mirror = side ? -1.0f : 1.0f;
        const float x = side ? curve(-400, -161, -75, t) : curve(250, 11, -75, t);
        const float angle = curve(-mirror * 0.785398f, mirror * 0.523599f, mirror * 0.785398f, t);
        draw({150.0f * side, 116, 150, 396}, x, curve(-233, -300, -208, t), t, -angle);
    }
    if (ms >= 1200) {
        const float t = part(1200, 500);
        draw({0, 0, 512, 116}, -247, -320 + 127 * t, t, 0);
    }
}

void Campaign::DrawMap(Graphics& graphics) {
    const SaveHero& hero = Hero();
    // On the hero's place the box shows the quests (DrawQuests), not name and description.
    if (cSageMenu* map = stack_.Find("MapMenu"); map && (pointed_ == hero.location || quest_focus_ >= 0)) {
        for (const char* text : {"str_name", "str_description"}) {
            if (Widget* found = map->Layout().Find(text)) found->text.clear();
        }
    }
    // [Read] 0x00135928: pointing at another place the quest buttons disappear too.
    if (cSageMenu* map = stack_.Find("MapMenu")) {
        for (std::size_t i = 0; i < 4; ++i) {
            if (Widget* button = map->Layout().Find("butt_quest" + std::to_string(i))) {
                // The slots without a quest stay in view, greyed (grey chalice).
                button->visible = pointed_ == hero.location || quest_focus_ >= 0;
                button->enabled = i < hero.active_quests.size();
            }
        }
    }
    // The cursor is drawn by MapView, where it is; the menu's fixed widget is turned off.
    if (cSageMenu* map = stack_.Find("MapMenu")) {
        if (Widget* cursor = map->Layout().Find("icon_gpcursor")) cursor->visible = false;
    }
    MapView::Walker walker;
    std::vector<std::string> route;
    bool ahead = false;  // the hero is still going towards the first place of the path
    if (journey_) {
        walker.x = x0_ + (x1_ - x0_) * static_cast<float>(walk_);
        walker.y = y0_ + (y1_ - y0_) * static_cast<float>(walk_);
        walker.angle = angle_;
        const auto& path = journey_->path();
        const auto here = std::find(path.begin(), path.end(), hero.location);
        if (here == path.end()) route.push_back(hero.location);
        route.insert(route.end(), here == path.end() ? path.begin() : here, path.end());
        // The hero's place is already the arrival one as soon as the leg starts (Journey::Next), except when stopping
        // halfway for an encounter.
        const MapPlace& first = program_.map.places.at(route.front());
        ahead = x1_ == static_cast<float>(first.x) && y1_ == static_cast<float>(first.y);
    } else {
        const MapPlace& here = program_.map.places.at(hero.location);
        walker.x = static_cast<float>(here.x);
        walker.y = static_cast<float>(here.y);
        if (pointed_ != hero.location) {
            const auto path = FindPath(hero, program_.map, hero.location, pointed_);
            if (!path.empty()) {
                route.push_back(hero.location);
                for (const std::string& place : path) {
                    if (place != route.back()) route.push_back(place);
                }
            }
        }
    }
    view_.Draw(graphics, hero, program_.map, marks_, walker, route, journey_ != nullptr, ahead, pointed_,
               [this](const std::string& code) { return PlaceName(code); });
    if (quest_focus_ >= 0) view_.DrawArrows(graphics, walker.x, walker.y, arrows_);
}

std::string Campaign::DateText(int date) const {
    // [Read] 0x00187968: months of 30 days, weeks of 7 with days 29 and 30 apart, 12 months, year 3900.
    const int day = date % 30;
    const int weekday = day < 28 ? day % 7 : day - 21;
    const auto name = [this](const char* kind, int index) {
        char tag[32];
        std::snprintf(tag, sizeof tag, "[%s_%02d]", kind, index);
        return program_.game.Text(tag);
    };
    const std::string values[] = {name("WEEKDAY", weekday), name("DAY", day), name("MONTH", date % 360 / 30),
                                  std::to_string(date / 360 + 3900)};
    std::string text = program_.game.Text("[DATE_FORMAT]");
    std::size_t at = 0;
    for (const std::string& value : values) {
        at = text.find('%', at);
        if (at == std::string::npos) break;
        text.replace(at, 2, value);
        at += value.size();
    }
    return text;
}

// [Read] 0x001366b0 (positions).
void Campaign::DrawQuests(Graphics& graphics, const SDL_FRect& area) {
    if (!active()) return;
    const SaveHero& hero = Hero();
    // Elsewhere the box describes the pointed place, with its little figure.
    if (pointed_ != hero.location && quest_focus_ < 0) {
        view_.DrawPicture(graphics, pointed_, area.x, area.y);
        return;
    }
    const int x = static_cast<int>(area.x), y = static_cast<int>(area.y);
    graphics.Text("font_system_blue", DateText(hero.date), x + 250, y - 10, kTextCenter);
    const std::vector<std::string> codes = ActiveQuests(hero);
    for (int row = 0; row < 4; ++row) {
        const int top = y + row * 25 + 19;
        if (row >= static_cast<int>(codes.size())) {
            graphics.Text("font_system", row == 0 ? program_.game.Text("[NOQUESTS0]") : "-", x + 29, top);
            continue;
        }
        if (row == quest_focus_) {
            graphics.Sheet("Assets/Skin/Skin_Battle_Misc.png", {0, 206, 200, 50},
                           {area.x + 25, area.y + static_cast<float>(row * 25 + 17), 420, 26}, false, 0.6f);
        }
        const std::string& code = codes[static_cast<std::size_t>(row)];
        const auto quest = quests_.find(code);
        if (quest == quests_.end()) continue;
        graphics.Text("font_system", program_.game.Text(quest->second.name_tag), x + 29, top);
        const SaveBytes<8>& entry = hero.active_quests[static_cast<std::size_t>(row)];
        graphics.Text("font_system", std::to_string(entry[4] | entry[5] << 8) + "%", x + 420, top);
    }
}

// [Read] 0x00101fc8: frame of 15 points above and below, entries of 30 with their icon, separator of 5 before "Cancel",
// centred on the place ([Verified] on the hero's place; the limits at the edges are [Hypothesis]). 256 wide, plus 64
// until the longest entry fits with 48 points of margin (0x00173858).
// An entry of the place menu that opens a group of quests, after a separator.
static bool OpensQuests(const std::vector<cCampaignPopupMenu::Entry>& entries, std::size_t i) {
    return !entries[i].cancel && entries[i].action == PlaceAction::QuestStep &&
           (i == 0 || entries[i - 1].cancel || entries[i - 1].action != PlaceAction::QuestStep);
}

Campaign::PopupBox Campaign::PopupPlace(Graphics& graphics, const cCampaignPopupMenu& popup) {
    PopupBox box;
    const auto place = program_.map.places.find(Hero().location);
    if (place == program_.map.places.end()) return box;
    const SDL_FPoint at = view_.Screen(static_cast<float>(place->second.x), static_cast<float>(place->second.y));
    const auto& entries = popup.Entries();
    // [Verified in PCSX2, 2026-12-16] the menu elements (0x00101fc8, type 11 = separator of 5): one before the group of
    // quests to resume (type 6) and one before "Cancel". [Hypothesis] a single separator for several quests.
    const bool has_quests = std::any_of(entries.begin(), entries.end(),
                                        [](const auto& entry) { return !entry.cancel && entry.action == PlaceAction::QuestStep; });
    const float height = 15 + 30.0f * entries.size() + 5 + (has_quests ? 5 : 0) + 15;
    box.width = 256;
    for (const auto& entry : entries) {
        while (box.width < static_cast<float>(graphics.Width("font_button", entry.label) + 48)) box.width += 64;
    }
    box.x = std::floor(std::clamp(at.x - box.width / 2, 0.0f, view_.Width() - box.width));
    box.y = std::floor(std::clamp(at.y - height / 2, 0.0f, kScreenHeight - height));
    float top = box.y + 15;
    for (std::size_t i = 0; i < entries.size(); ++i) {
        if (entries[i].cancel) top += 5;
        if (OpensQuests(entries, i)) top += 5;
        box.rows.push_back(top);
        top += 30;
    }
    return box;
}

bool Campaign::InPopup(Graphics& graphics, const cCampaignPopupMenu& popup, float x, float y, float margin) {
    const PopupBox box = PopupPlace(graphics, popup);
    if (box.rows.empty()) return false;
    // The box ends 15 points below the last entry.
    return x >= box.x - margin && x < box.x + box.width + margin && y >= box.y - margin &&
           y < box.rows.back() + 45 + margin;
}

bool Campaign::PointPopup(Graphics& graphics, const cCampaignPopupMenu& popup, float x, float y) {
    const PopupBox box = PopupPlace(graphics, popup);
    if (x < box.x || x >= box.x + box.width) return false;
    for (std::size_t i = 0; i < box.rows.size(); ++i) {
        if (y < box.rows[i] || y >= box.rows[i] + 30) continue;
        popup_choice_ = static_cast<int>(i);
        return true;
    }
    return false;
}

void Campaign::DrawPopup(Graphics& graphics, const cCampaignPopupMenu& popup) {
    const PopupBox box = PopupPlace(graphics, popup);
    if (box.rows.empty()) return;
    const auto& entries = popup.Entries();
    const float x = box.x, width = box.width;
    float y = box.y;
    // The bar is made of a 128 end, 64 tiles and a 64 end.
    const auto bar = [&graphics, x, &y, width](float top, float tall, float target) {
        graphics.Blit("bmp_skin_buttmisc", {256, top, 128, tall}, {x, y, 128, target});
        for (float left = 128; left < width - 64; left += 64) {
            graphics.Blit("bmp_skin_buttmisc", {384, top, 64, tall}, {x + left, y, 64, target});
        }
        graphics.Blit("bmp_skin_buttmisc", {448, top, 64, tall}, {x + width - 64, y, 64, target});
        y += target;
    };
    bar(396, 15, 15);
    for (std::size_t i = 0; i < entries.size(); ++i) {
        const auto& entry = entries[i];
        if (entry.cancel) bar(428, 5, 5);
        if (OpensQuests(entries, i)) bar(428, 5, 5);
        // [Read] 0x00101a28: the entry's code also chooses the icon.
        const int kind = entry.cancel ? 7 : entry.action == PlaceAction::SeekRune ? 8 : static_cast<int>(entry.action);
        const float row = y;
        bar(static_cast<int>(i) == popup_choice_ ? 461 : 434, 26, 30);
        const float icon = kind == 0 ? 256.0f : 281.0f + 25.0f * (kind - 1);
        graphics.Blit("bmp_skin_buttmisc", {icon, 488, 24, 24}, {x + 12, row + 2, 24, 24});
        graphics.Text("font_button", entry.label, static_cast<int>(x) + 40, static_cast<int>(row) - 1);
    }
    bar(412, 15, 15);
}

void Campaign::DrawOverlay(Graphics& graphics) {
    DrawIntro(graphics);
    if (slides_) {
        slides_->Draw(graphics, wide_scenes_, remaster_);
        return;
    }
    cSageMenu* top = stack_.Top();
    if (top && top->Name() == "MapMenu") view_.DrawCursor(graphics);
    if (const auto* popup = dynamic_cast<const cCampaignPopupMenu*>(top)) {
        DrawPopup(graphics, *popup);
        return;
    }
    const auto* talk = dynamic_cast<const cConversationMenu*>(top);
    if (!talk || !scene_) return;
    // The dialogue file names a .png, but on the disc the backgrounds are .jpg.
    std::string backdrop = Slashes(scene_->Backdrop());
    if (const std::size_t dot = backdrop.rfind(".png"); dot != std::string::npos) backdrop.replace(dot, 4, ".jpg");
    // [Read] ConversationMenu.xml and 0x0010b0c8; [Verified in game]: black bands above and below, the background 512
    // high, portraits of 256 (the right one mirrored), the SpeechBubble.png balloon at (145 or 396, 294) with the tip
    // towards the speaker, the place at the top and at the bottom "Continue" and "Skip". [Read] 0x0010b0c8 and
    // 0x0010a5dc: portraits wider than 256 take 512×512, and when one of them speaks the balloon is at (345 or 196,
    // 148).
    const float opening = talk->Opening();
    // Port: in 16:9 the drawing (2:1) takes the whole width and the bands get thinner; the portraits grow as much as it
    // does, balloon and writings keep their size.
    const float side_room = wide_dialogs_ ? wide::kShift / 2 : 0;
    const float left = -side_room, width = kScreenWidth + 2 * side_room, tall = width / 2;
    const float art_top = (kScreenHeight - tall) / 2, art_bottom = art_top + tall, grow = width / kScreenWidth;
    graphics.Fill({left, 0, width, art_top}, {0, 0, 0, 255});
    graphics.Fill({left, art_bottom, width, kScreenHeight - art_bottom}, {0, 0, 0, 255});
    // [Read] 0x0010a404: the background starts 32×16 large above the dialogue's place (or from the centre) and in 400
    // ms fills the band; meanwhile the screen below is visible. [Hypothesis] the place is the one on the map screen.
    SDL_FPoint from{kScreenWidth / 2, kScreenHeight / 2 + 30};
    if (const auto place = program_.map.places.find(scene_place_); place != program_.map.places.end()) {
        from = view_.Screen(static_cast<float>(place->second.x), static_cast<float>(place->second.y));
        from.x = std::clamp(from.x - view_.Extra() / 2, 0.0f, kScreenWidth - 1.0f);
        from.y = std::clamp(from.y, 0.0f, kScreenHeight - 1.0f);
    }
    const auto mix = [opening](float start, float end) { return start + (end - start) * opening; };
    const SDL_FRect art{mix(from.x - 16, left), mix(from.y - 46, art_top), mix(32, width), mix(16, tall)};
    const std::filesystem::path better =
        remaster_ ? remaster_->Find(std::filesystem::path(backdrop).filename().string() + ".png")
                  : std::filesystem::path();
    graphics.Cover(backdrop, art);
    if (!better.empty()) graphics.Picture(better, art, Remaster::kShare);
    if (opening >= 1) {
        bool large[2]{};
        for (int side = 0; side < 2; ++side) {
            const ConversationCharacter& character = scene_->Characters()[static_cast<std::size_t>(side)];
            if (!character.present) continue;
            const std::string portrait = character.player ? Utf8(Hero().portrait) : character.portrait;
            large[side] = graphics.SheetWidth(Slashes(portrait)) > 256;
            const float source = large[side] ? 512.0f : 256.0f, size = source * grow;
            graphics.Sheet(Slashes(portrait), {0, 0, source, source},
                           {side ? left + width - size : left, art_bottom - size, size, size}, side == 1);
        }
        // [Read] 0x0010a7d0, state 1: the balloon rises by 50 points while going from 50 to 255 of opacity.
        const float entrance = talk->Entrance();
        const bool right = talk->Speaker() == 1;
        const bool big = large[right ? 1 : 0];
        const float base_x = big ? (right ? 196.0f : 345.0f) : (right ? 396.0f : 145.0f);
        const float base_top = big ? 148.0f : 294.0f;
        // The tip (35 points from its side, 128 from the top) stays on the same point of the portrait, which grows.
        const float tail = right ? 445.0f : 35.0f;
        const float x = right ? left + width - (kScreenWidth - base_x - tail) * grow - tail
                              : left + (base_x + tail) * grow - tail;
        const float top = art_bottom - (640 - base_top - 128) * grow - 128;
        graphics.Sheet("Assets/Graphics/SpeechBubble.png", {0, 0, 480, 128}, {x, top + 50 * (1 - entrance), 480, 128}, right,
                       (50 + 205 * entrance) / 255);
        int row_y = static_cast<int>(top) + 10;
        for (const std::string& row : talk->Visible()) {
            graphics.Text("font_speech", row, static_cast<int>(x) + 20, row_y);
            row_y += graphics.LineHeight("font_speech");
        }
        // [Read] 0x0010b0c8: the balloon's arrow (496, 0) 16×8, at (+450, +93).
        if (talk->Arrow()) {
            graphics.Sheet("Assets/Graphics/SpeechBubble.png", {496, 0, 16, 8}, {x + 450, top + 93, 16, 8});
        }
        graphics.Text("font_button", PlaceName(scene_place_), 512, wide_dialogs_ ? 8 : 80, kTextCenter);
    }
    const std::string next = program_.game.Text("[PRESSCONT]");
    if (wide_dialogs_) {  // all on one line, in the thin band
        graphics.Draw(DrawImage{"img_gamepad_a", 512 - graphics.Width("font_system", next) / 2 - 38, 731, 32, 32});
        graphics.Text("font_system", next, 512, 736, kTextCenter);
    } else {
        graphics.Draw(DrawImage{"img_gamepad_a", 496, 650, 32, 32});
        graphics.Text("font_system", next, 512, 682, kTextCenter);
    }
    graphics.Draw(DrawImage{"img_gamepad_b", 770, wide_dialogs_ ? 732 : 658, 30, 30});
    graphics.Text("font_button", program_.game.Text("[SKIP]"), 806, wide_dialogs_ ? 732 : 658);
}

}  // namespace wargstone::port
