// La mappa segue `tools/map_draw.py` (ritagli di Sites.png); cursore a scatti, movimento del segnalino, menu del
// luogo e finestra di dialogo sono semplificati ([Ipotesi] o [Pianificato] dove detto).
#include "Campaign.hpp"

#include <algorithm>
#include <cmath>

#include "BinaryXml.hpp"
#include "CityMenu.hpp"
#include "RuneKeeper.hpp"
#include "menus/cConversationMenu.hpp"
#include "menus/cMapMenu.hpp"
#include "menus/cMessageMenu.hpp"
#include "menus/cNoticeMenus.hpp"

namespace wargstone::port {

namespace {

constexpr float kMapSide = 2048, kScreenWidth = 1024, kScreenHeight = 768;
constexpr double kWalkSeconds = 0.5;  // per tratta, nostro
const char* const kSites = "Assets/Graphics/Sites.png";

std::string Slashes(std::string path) {
    std::replace(path.begin(), path.end(), '\\', '/');
    return path;
}

const XmlElement* Root(const std::optional<XmlElement>& document) {
    return document && !document->children.empty() ? &document->children.front() : nullptr;
}

int Number(const XmlElement* element, const std::string& key) {
    return element ? std::atoi(element->Attribute(key).c_str()) : 0;
}

}  // namespace

Campaign::Campaign(Program program) : program_(std::move(program)), stack_(program_.stack) {
    const std::filesystem::path assets = program_.data / "pak/Assets";
    std::error_code error;
    for (const auto& entry : std::filesystem::directory_iterator(assets / "Cities", error)) {
        const auto document = LoadBinaryXml(entry.path().string());
        const XmlElement* root = Root(document);
        if (!root) continue;
        if (root->name == "City") cities_[root->Attribute("id")] = {Number(root->Child("Graphics"), "type")};
        if (root->name == "Waypoints") {
            for (const XmlElement& point : root->children) {
                waypoints_[point.Attribute("id")] = std::atoi(point.Attribute("type").c_str());
            }
        }
    }
    for (const auto& entry : std::filesystem::directory_iterator(assets / "Ruins", error)) {
        const auto document = LoadBinaryXml(entry.path().string());
        if (const XmlElement* root = Root(document)) {
            ruins_[root->Attribute("id")] = {Number(root->Child("Graphics"), "icon"), ""};
        }
    }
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
    if (hero < 0 || hero >= static_cast<int>(program_.game.heroes.size())) return;
    hero_ = hero;
    if (!program_.map.places.count(Hero().location)) Hero().location = "CBAR";  // [Ipotesi] eroe senza posizione
    order_ = ActiveQuests(Hero());
    pointed_ = Hero().location;
    quest_.reset();
    journey_.reset();
    road_.reset();
    entered_.clear();
    walk_ = 1;
    meeting_ = false;
    stack_.Open(std::make_unique<cMapMenu>(hero));
    // [Ipotesi] l'introduzione va all'eroe che non ha ancora fatto nulla.
    if (Hero().quests.empty() && Hero().active_quests.empty()) PlayScene("Assets/CutScenes/Chap1_Intro.xml");
}

void Campaign::Resume() {
    if (!active()) return;
    order_ = ActiveQuests(Hero());
    stack_.Open(std::make_unique<cMapMenu>(hero_));
    Point(pointed_);
}

void Campaign::Stop() {
    hero_ = -1;
    quest_.reset();
    journey_.reset();
    road_.reset();
    scene_.reset();
    slides_.reset();
    entered_.clear();
}

QuestContext Campaign::Context(int hero) const {
    const SaveHero& saved = program_.game.heroes.at(static_cast<std::size_t>(hero));
    QuestContext context;
    context.texts = &program_.texts;
    context.script_dir = (program_.data / "lua_src/Assets").generic_string();
    context.encounters = encounters_;
    context.items = items_;
    context.seed = static_cast<unsigned>(saved.date * 31 + saved.battles + 1);
    const auto profession = program_.game.professions.find(saved.profession);
    if (profession != program_.game.professions.end()) context.profession = profession->second;
    return context;
}

std::unique_ptr<QuestHost> Campaign::Host(const std::string& code, int hero) {
    program_.texts.Load((program_.data / "pak/Italian/Quests" / (code + "_Text.xml")).string());
    SaveHero& saved = program_.game.heroes.at(static_cast<std::size_t>(hero));
    auto host = std::make_unique<QuestHost>(saved, Context(hero));
    if (!host->Load(code, (program_.data / "lua_src/Assets/Quests" / (code + ".lua")).generic_string())) {
        SDL_Log("missione %s: %s", code.c_str(), host->error().c_str());
        return nullptr;
    }
    const std::vector<std::string> codes = ActiveQuests(saved);
    const auto found = std::find(codes.begin(), codes.end(), code);
    if (found != codes.end()) {
        const auto values = ReadQuestState(saved, codes.size());
        const auto index = static_cast<std::size_t>(found - codes.begin());
        if (index < values.size()) host->Restore(values[index]);
    }
    return host;
}

// Il valore di una missione ancora in corso torna al suo posto; di una conclusa si toglie.
void Campaign::StoreState(QuestHost& host, const std::string& code) {
    const std::vector<std::string> codes = ActiveQuests(Hero());
    if (std::find(codes.begin(), codes.end(), code) == codes.end()) {
        DropState(code);
        return;
    }
    const auto found = std::find(order_.begin(), order_.end(), code);
    const std::optional<int> state = host.State();
    if (found == order_.end() || !state) return;
    auto values = ReadQuestState(Hero(), order_.size());
    values.resize(order_.size(), 0);
    values[static_cast<std::size_t>(found - order_.begin())] = *state;
    if (!WriteQuestState(Hero(), values)) SDL_Log("stato della missione %s non salvato", code.c_str());
}

void Campaign::DropState(const std::string& code) {
    const auto found = std::find(order_.begin(), order_.end(), code);
    if (found == order_.end()) return;
    auto values = ReadQuestState(Hero(), order_.size());
    values.resize(order_.size(), 0);
    values.erase(values.begin() + (found - order_.begin()));
    order_.erase(found);
    WriteQuestState(Hero(), values);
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
    }
    return status;
}

std::string Campaign::QuestAction(int hero, const std::string& place) {
    for (const std::string& code : ActiveQuests(program_.game.heroes.at(static_cast<std::size_t>(hero)))) {
        if (auto host = Host(code, hero)) {
            const std::string action = host->Action(place);
            if (!action.empty()) return action;
        }
    }
    return "";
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
            // La missione nuova è l'ultima: il suo valore parte da zero, poi OnBegin.
            auto values = ReadQuestState(Hero(), order_.size());
            values.resize(order_.size(), 0);
            values.push_back(0);
            WriteQuestState(Hero(), values);
            order_.push_back(request.screen);
            Run(request.screen, [](QuestHost& host) { host.Begin(); });
            return true;
        }
        case Kind::QuestAbandoned: DropState(request.screen); program_.save(); return true;
        case Kind::QuestStep:
            for (const std::string& code : ActiveQuests(Hero())) {
                auto host = Host(code, hero_);
                if (!host || host->Action(request.screen).empty()) continue;
                Run(code, [&request](QuestHost& found) { found.Execute(request.screen); });
                break;
            }
            return true;
        default: return false;
    }
}

void Campaign::Travel(const std::string& destination) {
    if (journey_) return;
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
        stack_.Open(std::make_unique<cMessageMenu>("[CITY_" + destination + "_NAME]", "[NOPATH]"));
        return;
    }
    const MapPlace& from = program_.map.places.at(hero.location);
    x0_ = x1_ = static_cast<float>(from.x);
    y0_ = y1_ = static_cast<float>(from.y);
    walk_ = 1;
}

// La prossima tappa: o metà tratta con un incontro, o l'arrivo a un luogo.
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
        program_.save();
        return;
    }
    if (step.event == Journey::Event::Encounter) {
        // Metà strada verso il prossimo luogo del percorso.
        const auto& path = journey_->path();
        const auto here = std::find(path.begin(), path.end(), Hero().location);
        const std::string next = here == path.end() ? path.front()
                                 : here + 1 == path.end() ? *here : *(here + 1);
        const MapPlace& to = program_.map.places.at(next);
        x1_ = (x0_ + static_cast<float>(to.x)) / 2;
        y1_ = (y0_ + static_cast<float>(to.y)) / 2;
        meeting_ = true;
        return;
    }
    const MapPlace& to = program_.map.places.at(step.place);
    x1_ = static_cast<float>(to.x);
    y1_ = static_cast<float>(to.y);
    pointed_ = step.place;
    for (const std::string& code : ActiveQuests(Hero())) entered_.push_back(code);
    if (before && !step.revolt.empty()) SDL_Log("ribellione a %s", step.revolt.c_str());
    if (!step.revolt.empty()) {
        stack_.Open(std::make_unique<cMessageMenu>("[CITY_" + step.revolt + "_NAME]", "[REBELLION]"));
    }
}

void Campaign::Meet() {
    meeting_ = false;
    Meet(road_->encounter_monster(), road_->encounter_scale());
}

void Campaign::Meet(const std::string& monster, bool scale) {
    const auto data = LoadMonsterData((program_.data / "pak/Assets/Monsters" / (monster + ".xml")).string());
    if (!data) {
        if (journey_) journey_->Resolve(true);
        return;
    }
    const int level = scale ? std::max(data->base_level, Hero().level) : data->base_level;
    stack_.Open(std::make_unique<cMonsterInfoMenu>(
        hero_, cMonsterInfoMenu::Setup{cMonsterInfoMenu::Source::Encounter, monster, "", Hero().CanCapture(*data), level},
        [this, monster, level](cMonsterInfoMenu::Choice choice) {
            using Choice = cMonsterInfoMenu::Choice;
            if (choice == Choice::Capture) {
                // [Ipotesi] catturato o no, lo scontro è superato solo se la prova riesce.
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
        }));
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
    else SDL_Log("scena non letta: %s", file.c_str());
}

void Campaign::Teleport(const std::string& place) {
    const auto found = program_.map.places.find(place);
    if (!active() || found == program_.map.places.end()) return;
    Hero().location = place;
    x0_ = x1_ = static_cast<float>(found->second.x);
    y0_ = y1_ = static_cast<float>(found->second.y);
    walk_ = 1;
    Point(place);
}

void Campaign::SeekRune(const std::string& place) {
    if (!program_.game.rune_sites) return;
    const RuneSite* site = RuneToSeek(Hero(), *program_.game.rune_sites, place);
    if (!site) return;
    const RuneSite found = *site;
    stack_.Open(std::make_unique<cMonsterInfoMenu>(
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
        }));
}

void Campaign::Converse(const QuestRequest& request) {
    const std::filesystem::path file = program_.data / "pak" / Slashes(request.file);
    const auto document = LoadBinaryXml(file.string());
    auto conversation = std::make_unique<cConversation>();
    if (!document || !conversation->Load(*document)) {
        SDL_Log("dialogo non letto: %s", request.file.c_str());
        return;
    }
    program_.texts.Load(
        (program_.data / "pak/Italian/Conversations" / (file.stem().string() + "_Text.xml")).string());
    bool female = false;
    const auto profession = program_.game.professions.find(Hero().profession);
    if (profession != program_.game.professions.end()) female = profession->second.Female(Hero().portrait_variant);
    scene_ = std::make_unique<cConversation>(*conversation);
    stack_.Open(std::make_unique<cConversationMenu>(
        *conversation, !female, true,
        [this](const std::string&, const std::string& function) {
            if (quest_) quest_->Callback(function);
        },
        [this] { scene_.reset(); }));
}

void Campaign::Serve(const QuestRequest& request) {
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
            program_.fight(
                hero_, battle.monster,
                [battle, level, scale](BattleSetup& setup) { return QuestOpponent(setup, battle, level, scale); },
                battle.name_tag.empty() ? "" : program_.game.Text(battle.name_tag), [this](bool won) {
                    if (quest_) quest_->CompleteAction(location_, won);
                },
                "[BATTLE]");  // [Ipotesi] le missioni nel gioco usano un nome proprio, non ricostruito
            break;
        }
        case QuestRequestKind::Message:
            stack_.Open(std::make_unique<cMessageMenu>(
                request.title, request.text, [call, function = request.callback] { call(function); },
                "QuestMessageMenu"));
            break;
        case QuestRequestKind::RewardMenu: {
            std::string reward = "+" + std::to_string(quest_->reward_xp()) + " XP   +" +
                                 std::to_string(quest_->reward_gold()) + " oro";
            stack_.Open(std::make_unique<cQuestRewardMenu>(
                request.title, request.text, reward, [call, function = request.callback] { call(function); }));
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
            break;
        case QuestRequestKind::Cutscene: PlayScene(request.file); break;
        case QuestRequestKind::Credits: stack_.Open(std::make_unique<cCreditsMenu>(true)); break;
    }
}

void Campaign::Pump() {
    if (quest_) {
        if (!quest_->requests().empty()) {
            const QuestRequest request = quest_->requests().front();
            quest_->requests().pop_front();
            Serve(request);
            return;
        }
        if (quest_->ResumePart()) return;
        if (!quest_->error().empty()) SDL_Log("missione %s: %s", quest_code_.c_str(), quest_->error().c_str());
        StoreState(*quest_, quest_code_);
        quest_.reset();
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
    clock_ += seconds;
    if (!active()) return;
    if (slides_) {
        slides_->Update(seconds);
        std::string voice;
        if (slides_->VoiceDue(voice) && program_.voice) program_.voice(voice);
        if (slides_->Finished()) slides_.reset();
        return;
    }
    if (walk_ < 1) {
        walk_ = std::min(1.0, walk_ + seconds / kWalkSeconds);
        return;
    }
    cSageMenu* top = stack_.Top();
    if (top && top->Name() == "MapMenu") Pump();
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

// Il luogo visibile più vicino in quella direzione, preferendo quelli allineati.
void Campaign::MoveCursor(int dx, int dy) {
    const auto current = program_.map.places.find(pointed_);
    if (current == program_.map.places.end()) return;
    std::string best;
    float best_score = 1e9f;
    for (const auto& [code, place] : program_.map.places) {
        if (code == pointed_ || !PlaceVisible(Hero(), program_.map, code)) continue;
        const float along = static_cast<float>((place.x - current->second.x) * dx + (place.y - current->second.y) * dy);
        const float across = std::abs(static_cast<float>((place.x - current->second.x) * dy -
                                                         (place.y - current->second.y) * dx));
        if (along <= 0 || across > along * 2) continue;
        const float score = along + 2 * across;
        if (score < best_score) best = code, best_score = score;
    }
    if (!best.empty()) Point(best);
}

bool Campaign::Key(const std::string& key) {
    cSageMenu* top = stack_.Top();
    if (!active() || !top) return false;
    if (slides_) {
        if (key == "a" || key == "b" || key == "start") slides_.reset();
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
    if (auto* popup = dynamic_cast<cCampaignPopupMenu*>(top)) {
        const int count = static_cast<int>(popup->Entries().size());
        if (count == 0) return true;
        if (key == "up") popup_choice_ = (popup_choice_ + count - 1) % count;
        if (key == "down") popup_choice_ = (popup_choice_ + 1) % count;
        if (key == "a" || key == "b") {
            const int chosen = key == "b" ? count - 1 : popup_choice_;
            popup_choice_ = 0;
            stack_.Run([chosen](cSageMenu& menu) { menu.OnCommand(chosen); });
        }
        return true;
    }
    if (dynamic_cast<cMapMenu*>(top)) {
        if (journey_ || quest_ || walk_ < 1) return key != "start";  // in viaggio si può solo mettere in pausa
        if (key == "left") MoveCursor(-1, 0);
        else if (key == "right") MoveCursor(1, 0);
        else if (key == "up") MoveCursor(0, -1);
        else if (key == "down") MoveCursor(0, 1);
        else if (key == "a") {
            popup_choice_ = 0;
            const std::string place = pointed_;
            stack_.Run([&place](cSageMenu& menu) { static_cast<cMapMenu&>(menu).Choose(place); });
        } else {
            return false;
        }
        return true;
    }
    return false;
}

void Campaign::DrawMap(Graphics& graphics) {
    const SaveHero& hero = Hero();
    // Sul luogo dell'eroe il riquadro mostra le missioni (DrawQuests), non nome e descrizione.
    if (cSageMenu* map = stack_.Find("MapMenu"); map && pointed_ == hero.location) {
        for (const char* text : {"str_name", "str_description"}) {
            if (Widget* found = map->Layout().Find(text)) found->text.clear();
        }
    }
    const auto centre = program_.map.places.find(pointed_);
    float want_x = x0_ + (x1_ - x0_) * static_cast<float>(walk_), want_y = y0_ + (y1_ - y0_) * static_cast<float>(walk_);
    if (!journey_ && centre != program_.map.places.end()) {
        want_x = static_cast<float>(centre->second.x);
        want_y = static_cast<float>(centre->second.y);
    }
    camera_x_ = std::floor(std::clamp(want_x - kScreenWidth / 2, 0.0f, kMapSide - kScreenWidth));
    camera_y_ = std::floor(std::clamp(want_y - kScreenHeight / 2, 0.0f, kMapSide - kScreenHeight));
    for (int row = 0; row < 4; ++row) {
        for (int column = 0; column < 4; ++column) {
            const SDL_FRect tile{column * 512 - camera_x_, row * 512 - camera_y_, 512, 512};
            if (tile.x >= kScreenWidth || tile.y >= kScreenHeight || tile.x + 512 <= 0 || tile.y + 512 <= 0) continue;
            graphics.Cover("Assets/Graphics/Map" + std::to_string(row) + std::to_string(column) + ".jpg", tile);
        }
    }
    const auto visible = [&](const std::string& code) { return PlaceVisible(hero, program_.map, code); };
    for (const auto& [from, to] : program_.map.roads) {
        if (!visible(from) || !visible(to)) continue;
        const MapPlace &a = program_.map.places.at(from), &b = program_.map.places.at(to);
        graphics.Line(a.x - camera_x_, a.y - camera_y_, b.x - camera_x_, b.y - camera_y_, {70, 40, 20, 200});
    }
    const auto piece = [&](float sx, float sy, float side, float x, float y) {
        graphics.Sheet(kSites, {sx, sy, side, side}, {x - side / 2, y - side / 2, side, side});
    };
    for (const auto& [code, place] : program_.map.places) {
        if (!visible(code)) continue;
        const float x = place.x - camera_x_, y = place.y - camera_y_;
        if (x < -100 || y < -100 || x > kScreenWidth + 100 || y > kScreenHeight + 100) continue;
        if (place.kind == PlaceKind::City) {
            // Grigio o teschio secondo il tipo; con la bandiera che sventola se conquistata.
            const float line = 100 + 64.0f * cities_[code].type;
            bool held = false;
            for (const SaveBytes<12>& entry : hero.places) {
                if (std::string(entry.begin(), entry.begin() + 4) == code) held = entry[4] != 0;
            }
            const float frame = held ? 128 + 64.0f * (static_cast<int>(clock_ * 8) % 4) : 64;
            piece(frame, line, 64, x, y);
            graphics.Text("font_quest_large", PlaceName(code), static_cast<int>(x), static_cast<int>(y) + 14,
                          kTextCenter);
        } else if (place.kind == PlaceKind::Ruin) {
            const int icon = ruins_[code].first;
            piece((icon % 4) * 128.0f, (icon / 4) * 64.0f + 228, 64, x, y);
            graphics.Text("font_quest_medium", PlaceName(code), static_cast<int>(x), static_cast<int>(y) - 50,
                          kTextCenter);
        } else {
            piece(waypoints_[code] * 112.0f, 484, 28, x, y);
            if (code == pointed_) {
                graphics.Text("font_quest_small", PlaceName(code), static_cast<int>(x), static_cast<int>(y) + 12,
                              kTextCenter);
            }
        }
    }
    // [Ipotesi] un incontro è un segnale a metà della sua strada (nel gioco cammina il mostro).
    for (const auto& [code, encounter] : encounters_) {
        const bool present = std::any_of(hero.encounters.begin(), hero.encounters.end(), [&](const auto& entry) {
            return std::string(entry.begin(), entry.begin() + 4) == code;
        });
        const auto a = program_.map.places.find(encounter.start), b = program_.map.places.find(encounter.end);
        if (!present || a == program_.map.places.end() || b == program_.map.places.end()) continue;
        piece(448, 100, 18, (a->second.x + b->second.x) / 2.0f - camera_x_,
              (a->second.y + b->second.y) / 2.0f - camera_y_);
    }
    // Il cursore e l'eroe ([Pianificato] le figure animate: qui il ritratto).
    if (centre != program_.map.places.end() && !journey_) {
        const float pulse = 3 * static_cast<float>(std::sin(clock_ * 5));
        graphics.Frame({centre->second.x - camera_x_ - 26 - pulse, centre->second.y - camera_y_ - 26 - pulse,
                        52 + 2 * pulse, 52 + 2 * pulse},
                       {255, 255, 255, 255});
    }
    float x = 0, y = 0;
    if (journey_) {
        x = x0_ + (x1_ - x0_) * static_cast<float>(walk_);
        y = y0_ + (y1_ - y0_) * static_cast<float>(walk_);
    } else {
        const MapPlace& here = program_.map.places.at(hero.location);
        x = static_cast<float>(here.x);
        y = static_cast<float>(here.y);
    }
    const SDL_FRect marker{x - camera_x_ - 22, y - camera_y_ - 60, 44, 44};
    graphics.Sheet(Utf8(hero.portrait), {0, 0, 256, 256}, marker);
    graphics.Frame(marker, {255, 210, 60, 255});
}

// [Letta] 0x001366b0 (posizioni). [Pianificato] la data composta come nel gioco: qui solo il numero del giorno.
void Campaign::DrawQuests(Graphics& graphics, const SDL_FRect& area) {
    if (!active()) return;
    const SaveHero& hero = Hero();
    if (pointed_ != hero.location) return;  // altrove il riquadro descrive il luogo indicato
    const int x = static_cast<int>(area.x), y = static_cast<int>(area.y);
    graphics.Text("font_system_blue", "Giorno " + std::to_string(hero.date), x + 250, y - 10, kTextCenter);
    const std::vector<std::string> codes = ActiveQuests(hero);
    for (int row = 0; row < 4; ++row) {
        const int top = y + row * 25 + 19;
        if (row >= static_cast<int>(codes.size())) {
            graphics.Text("font_system", row == 0 ? program_.game.Text("[NOQUESTS0]") : "-", x + 29, top);
            continue;
        }
        const std::string& code = codes[static_cast<std::size_t>(row)];
        const auto quest = quests_.find(code);
        if (quest == quests_.end()) continue;
        graphics.Text("font_system", program_.game.Text(quest->second.name_tag), x + 29, top);
        const SaveBytes<8>& entry = hero.active_quests[static_cast<std::size_t>(row)];
        graphics.Text("font_system", std::to_string(entry[4] | entry[5] << 8) + "%", x + 420, top);
    }
}

void Campaign::DrawOverlay(Graphics& graphics) {
    if (slides_) {
        slides_->Draw(graphics);
        return;
    }
    cSageMenu* top = stack_.Top();
    if (const auto* popup = dynamic_cast<const cCampaignPopupMenu*>(top)) {
        const float height = 34.0f * popup->Entries().size() + 24, x = 312, y = 384 - height / 2;
        graphics.Fill({x, y, 400, height}, {20, 14, 10, 235});
        graphics.Frame({x, y, 400, height}, {200, 170, 110, 255});
        for (std::size_t i = 0; i < popup->Entries().size(); ++i) {
            const float row = y + 12 + 34.0f * i;
            if (static_cast<int>(i) == popup_choice_) graphics.Fill({x + 6, row, 388, 32}, {150, 40, 30, 255});
            graphics.Text("font_button", popup->Entries()[i].label, 512, static_cast<int>(row), kTextCenter);
        }
        return;
    }
    const auto* talk = dynamic_cast<const cConversationMenu*>(top);
    if (!talk || !scene_) return;
    // Il file dei dialoghi nomina un .png, ma nel disco i fondi sono .jpg.
    std::string backdrop = Slashes(scene_->Backdrop());
    if (const std::size_t dot = backdrop.rfind(".png"); dot != std::string::npos) backdrop.replace(dot, 4, ".jpg");
    graphics.Fill({0, 0, kScreenWidth, kScreenHeight}, {0, 0, 0, 255});
    graphics.Cover(backdrop, {0, 0, kScreenWidth, kScreenHeight});
    for (int side = 0; side < 2; ++side) {
        const ConversationCharacter& character = scene_->Characters()[static_cast<std::size_t>(side)];
        if (!character.present) continue;
        const std::string portrait = character.player ? Utf8(Hero().portrait) : character.portrait;
        const float size = 384;
        graphics.Sheet(Slashes(portrait), {0, 0, 256, 256}, {side ? kScreenWidth - size : 0, kScreenHeight - size, size, size},
                       side == 1);
    }
    const ConversationCharacter& speaker = scene_->Characters()[static_cast<std::size_t>(talk->Speaker() == 1)];
    const std::string name = speaker.player ? Utf8(Hero().name) : program_.game.Text(speaker.name);
    graphics.Fill({192, 200, 640, 200}, {240, 232, 210, 240});
    graphics.Frame({192, 200, 640, 200}, {90, 60, 30, 255});
    graphics.Text("font_button", name, talk->Speaker() == 1 ? 812 : 212, 204,
                  talk->Speaker() == 1 ? kTextRight : kTextLeft);
    graphics.Draw(DrawText{"font_speech", talk->Line(), 212, 244, 600, 150, kTextLeft});
}

}  // namespace wargstone::port
