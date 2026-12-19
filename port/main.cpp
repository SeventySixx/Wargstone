// Programma nativo, tappa 1 (docs/PORTING_PLAN.md): finestra 1024x768, pila dei menu, pad e tastiera.
//
// Uso: wargstone [--data CARTELLA] [--save FILE] [--saves CARTELLA] [--keys TASTI|-] [--shot FILE.png]
// Il programma salva in file suoi nella cartella dell'utente (PcSave, D-014), o in quella di --saves.
// FILE di --save: il file `BESLES-54995` estratto dalla memory card (tools/ps2_memcard.py), da cui importare la prima
// volta; è solo letto.
// TASTI: elenco separato da virgole di up, down, left, right, a, b, x, y, start, back, left_bumper...
// Con --shot la finestra resta nascosta: si eseguono i tasti, si salva l'immagine e si esce.
#include <cstring>
#include <SDL3/SDL.h>
#include <SDL3/SDL_main.h>

#include <algorithm>
#include <ctime>
#include <cmath>
#include <filesystem>
#include <fstream>
#include <future>
#include <iostream>
#include <iterator>
#include <memory>
#include <sstream>
#include <optional>
#include <random>
#include <string>

#include "Audio.hpp"
#include "Battle.hpp"
#include "Campaign.hpp"
#include "Tutorial.hpp"
#include "Install.hpp"
#include "Setup.hpp"
#include "Graphics.hpp"
#include "Lists.hpp"
#include "Movies.hpp"
#include "Names.hpp"
#include "PcSave.hpp"
#include "Puzzle.hpp"
#include "KeyBindings.hpp"
#include "Language.hpp"
#include "SettingsOverlay.hpp"
#include "WideLayout.hpp"
#include "menus/cCityMenu.hpp"
#include "HeroPanel.hpp"
#include "HeroProgress.hpp"
#include "menus/cLevelUpMenu.hpp"
#include "menus/cHeroDetailsMenu.hpp"
#include "menus/cMessageMenu.hpp"
#include "menus/cPauseMenu.hpp"
#include "menus/cSelectMenu.hpp"
#include "menus/cTavernMenu.hpp"
#include "menus/cNoticeMenus.hpp"
#include "menus/cCreateHeroMenu.hpp"
#include "menus/cChooseOpponentMenu.hpp"
#include "menus/cConversationMenu.hpp"
#include "menus/cMapMenu.hpp"
#include "menus/cHeroDetailsMenu.hpp"
#include "menus/cMainMenu.hpp"
#include "menus/cSinglePlayerMenu.hpp"
#include "menus/cVictoryMenu.hpp"

using namespace wargstone;

namespace {

constexpr int kWidth = 1024, kHeight = 768;

// I dati di gioco che le schermate leggono; le tabelle non ancora caricate restano vuote.
// Il premio di ogni `Awards/*.lua`: OnAddAward chiama QUEST_ADD_SKILL(abilità, punti). Il numero è la costante
// (float di 32 bit, tipo 3) che nel blocco compilato segue il nome dell'abilità.
std::map<std::string, std::pair<int, int>> LoadAwards(const std::string& folder) {
    static const char* const kSkills[7] = {"SKILL_EARTH", "SKILL_FIRE",    "SKILL_AIR",   "SKILL_WATER",
                                           "SKILL_BATTLE", "SKILL_CUNNING", "SKILL_MORALE"};
    std::map<std::string, std::pair<int, int>> awards;
    std::error_code error;
    for (const auto& entry : std::filesystem::directory_iterator(folder, error)) {
        if (entry.path().extension() != ".lua") continue;
        std::ifstream file(entry.path(), std::ios::binary);
        const std::string code{std::istreambuf_iterator<char>(file), std::istreambuf_iterator<char>()};
        for (int skill = 0; skill < 7; ++skill) {
            const std::string name(kSkills[skill], std::string(kSkills[skill]).size() + 1);  // con lo zero finale
            const std::size_t at = code.find(name);
            if (at == std::string::npos || at + name.size() + 5 > code.size() || code[at + name.size()] != 3) continue;
            float points = 0;
            std::memcpy(&points, code.data() + at + name.size() + 1, sizeof points);
            awards[entry.path().stem().string()] = {skill, static_cast<int>(points)};
            break;
        }
    }
    return awards;
}

struct Data {
    TextLibrary texts;
    WorldMap map;
    std::vector<Rumor> rumors;
    std::vector<QuestData> quests;
    ItemTable items;
    std::vector<CompanionData> companions;
    std::vector<MonsterData> monsters;
    SpellTable spells;
    RuneTable runes;
    cHiScoreTable records[2];
    std::vector<RuneSite> rune_sites;
    MenuGame game;
    mutable std::optional<port::PcSave> store;  // vuoto = non si scrive
    mutable double save_icon = 0;               // secondi per cui resta il simbolo del salvataggio
    mutable std::future<void> writing;          // dopo `store`: alla chiusura si aspetta prima di distruggerlo

    // La scrittura arriva fino al disco e dura diversi millisecondi: va su un altro thread, con una copia dei dati,
    // o il viaggio sulla mappa scatta a ogni tappa. Una alla volta, nell'ordine in cui sono chieste.
    void Save() const {
        if (!store) return;
        if (writing.valid()) writing.get();
        writing = std::async(std::launch::async, [this, heroes = game.heroes, table = records[0].Save()] {
            std::string error;
            if (!store->Write(heroes, table, error)) SDL_Log("salvataggio non scritto: %s", error.c_str());
        });
        save_icon = 3;
    }

    // I testi della lingua scelta, anche al posto di un'altra: quelli di missioni e dialoghi già letti si rileggono.
    void LoadTexts(const std::filesystem::path& pak) {
        const std::vector<std::string> read = texts.Files();
        texts = TextLibrary{};
        const std::filesystem::path language = pak / port::LanguageFolder();
        std::error_code error;
        // I testi propri della PS2 (PlatformText) stanno in `ps2/`.
        for (const auto& folder : {language, language / "ps2"}) {
            for (const auto& entry : std::filesystem::directory_iterator(folder, error)) {
                if (entry.path().extension() == ".xml") texts.Load(entry.path().string());
            }
        }
        for (std::string path : read) {
            for (const port::LanguageInfo& other : port::kLanguages) {
                for (const char* kind : {"Quests", "Conversations"}) {
                    const std::string from = std::string("pak/") + other.folder + "/" + kind;
                    if (const std::size_t at = path.find(from); at != std::string::npos) {
                        path.replace(at, from.size(), "pak/" + port::LanguageFolder() + "/" + kind);
                        texts.Load(path);
                    }
                }
            }
        }
        for (const RuneTable::Forged& forged : runes.AllForged()) {
            std::string name = texts.Get("[RUNE_" + forged.power + "_HELP]");
            if (const std::size_t at = name.find("%s"); at != std::string::npos) {
                name.replace(at, 2, texts.Get("[RUNE_" + forged.base + "_" + forged.modifier + "_NAME]"));
            }
            texts.Add("[ITEM_" + forged.code + "_NAME]", name);
            texts.Add("[ITEM_" + forged.code + "_POWER]",
                      texts.FormatInt("[RUNE_" + forged.base + "_DESC]", runes.BaseData(forged.code)) + " " +
                          texts.FormatInt("[RUNE_" + forged.power + "_DESC]", runes.PowerData(forged.code)));
        }
    }

    bool Load(const std::filesystem::path& pak) {
        std::error_code error;
        for (const auto& entry : std::filesystem::directory_iterator(pak / "Assets/Professions", error)) {
            if (const auto profession = LoadProfessionData(entry.path().string())) {
                game.professions[profession->code] = *profession;
            }
        }
        const std::string assets = (pak / "Assets").generic_string();
        map = LoadWorldMap(assets);
        rumors = LoadRumors(assets + "/Rumors");
        rune_sites = LoadRuneSites(assets + "/Runes/Runes.xml");
        items = LoadItemTable(assets + "/Items");
        companions = LoadCompanions(assets + "/Companions");
        game.awards = LoadAwards(assets + "/Awards");
        runes.Load(assets + "/Runes/Runes.xml");
        // [Verificato in gioco] un oggetto forgiato si chiama "<base e modifica> <potenza>" ("Kriss dell'Avarizia"),
        // si descrive con l'effetto della base seguito da quello della potenza, sta nel posto della base e si vende
        // a un quarto di kRunicCost. Entrano nella tabella degli oggetti, che così li tratta come gli altri.
        for (const RuneTable::Forged& forged : runes.AllForged()) {
            ShopItem item;
            item.code = forged.code;
            item.location = forged.location;
            item.cost = kRunicCost;
            item.icon = forged.icon;
            items.push_back(item);
        }
        for (const auto& file : Files(pak / "Assets/Monsters")) {
            if (const auto monster = LoadMonsterData(file.string())) monsters.push_back(*monster);
        }
        for (const auto& file : Files(pak / "Assets/Quests")) {
            if (const auto quest = LoadQuestData(file.string())) quests.push_back(*quest);
        }
        for (const auto& file : Files(pak / "Assets/Spells")) spells.LoadXmlFile(file.string());
        LoadTexts(pak);
        game.texts = &texts;
        game.map = &map;
        game.rumors = &rumors;
        game.quests = &quests;
        game.items = &items;
        game.companions = &companions;
        game.monsters = &monsters;
        game.spells = &spells;
        game.runes = &runes;
        game.records[0] = &records[0];
        game.records[1] = &records[1];
        game.rune_sites = &rune_sites;
        // [Pianificato] il generatore di nomi del gioco (file `.nam`).
        return texts.size() > 0 && !game.professions.empty();
    }

    // [Ipotesi] il gioco tiene le tabelle in ordine di nome di file.
    static std::vector<std::filesystem::path> Files(const std::filesystem::path& folder) {
        std::error_code error;
        std::vector<std::filesystem::path> files;
        for (const auto& entry : std::filesystem::directory_iterator(folder, error)) {
            if (entry.path().extension() == ".xml") files.push_back(entry.path());
        }
        std::sort(files.begin(), files.end());
        return files;
    }

    // Gli eroi del salvataggio per PC; la prima volta, quelli del file della memory card `card`.
    void LoadHeroes(const std::filesystem::path& card) {
        if (store) {
            port::PcSave::Content content = store->Load();
            for (const std::string& problem : content.problems) SDL_Log("salvataggio: %s", problem.c_str());
            game.heroes = std::move(content.heroes);
            records[0].Load(content.records);
        }
        if ((!store || !store->HasData()) && ImportCard(card)) Save();
        // «Last Hero» viene poi dalle impostazioni del porting; [Pianificato] quelle del salvataggio del gioco.
        if (!game.heroes.empty()) game.last_hero = game.heroes.front().name;
    }

    // Aggiunge gli eroi e i record del file della memory card, che resta com'è. Falso se non è leggibile.
    bool ImportCard(const std::filesystem::path& card) {
        const auto found = ReadSaveRecords(card.string());
        if (!found) {
            SDL_Log("nessun salvataggio in %s", card.string().c_str());
            return false;
        }
        std::ifstream in(card, std::ios::binary);
        const std::vector<std::uint8_t> file{std::istreambuf_iterator<char>(in), std::istreambuf_iterator<char>()};
        if (file.size() >= kSaveRecordsAt + kSaveRecordsSize) {
            const auto first = file.begin() + static_cast<std::ptrdiff_t>(kSaveRecordsAt);
            records[0].Load({first, first + static_cast<std::ptrdiff_t>(kSaveRecordsSize)});
        }
        for (const auto& record : *found) {
            auto hero = ParseHero(record);
            if (!hero) {
                SDL_Log("un eroe della memory card non è leggibile: non importato");
                continue;
            }
            const bool present = std::any_of(game.heroes.begin(), game.heroes.end(),
                                             [&](const SaveHero& other) { return other.name == hero->name; });
            if (!present) game.heroes.push_back(std::move(*hero));
        }
        return true;
    }
};

// La battaglia in corso, se c'è.
struct Session {
    std::unique_ptr<port::Battle> battle;
    int hero = 0, rival = 0;  // rival: il secondo eroe nella sfida a due
    bool handicap = false;    // sfida a due
    bool menu_done = false;  // cGameMenu si è chiusa a battaglia finita
    bool reported = false;   // la schermata di fine è stata aperta
    double pause = 0;        // attesa prima della mossa del mostro
    std::function<void(bool)> done;  // battaglia della campagna: che cosa fare dopo
    bool won = false;
};

// Il fumetto delle mosse suggerite dalle lezioni (cOppTuteMenu, 0x0013b2d0): riquadro e testo.
struct Bubble {
    SDL_FRect source, target, body;  // `body`: dove sta il testo
    std::string sheet, text;
};

// «TUTORIAL_OPPTUTE_SWAP x1,y1,x2,y2,testo,0,1» e simili. [Letta] 0x001c4ef8, 0x001c4c80, 0x001c49c0 i punti di
// partenza (la casella è il centro, da 312+25 e 196+25 a passi di 50); [Verificato in gioco] sullo scambio
// orizzontale la posizione del fumetto rispetto alle gemme; le altre seguono dagli spostamenti letti.
std::optional<Bubble> ParseBubble(const std::string& call, const MenuGame& game) {
    const std::size_t space = call.find(' ');
    if (space == std::string::npos) return std::nullopt;
    const std::string name = call.substr(0, space);
    const std::size_t numbers = name == "TUTORIAL_OPPTUTE_SPELL" ? 1 : name == "TUTORIAL_OPPTUTE_GEM" ? 2
                                : name == "TUTORIAL_OPPTUTE_SWAP" ? 4 : 0;
    if (numbers == 0) return std::nullopt;
    std::string rest = call.substr(space + 1);
    int value[4] = {};
    for (std::size_t i = 0; i < numbers; ++i) {
        const std::size_t comma = rest.find(',');
        if (comma == std::string::npos) return std::nullopt;
        value[i] = std::atoi(rest.c_str());
        rest.erase(0, comma + 1);
    }
    for (int i = 0; i < 2; ++i) {  // i due indicatori in coda
        if (const std::size_t comma = rest.rfind(','); comma != std::string::npos) rest.erase(comma);
    }
    const auto centre_x = [](int x) { return 337.0f + 50.0f * static_cast<float>(x - 1); };
    const auto centre_y = [](int y) { return 221.0f + 50.0f * static_cast<float>(y - 1); };
    Bubble bubble;
    bubble.sheet = "Assets/Graphics/ps2/OppTuteDialog_50.png";
    bubble.text = game.Text(rest);
    float left = 0, top = 0;
    if (name == "TUTORIAL_OPPTUTE_SWAP" && value[0] == value[2]) {  // scambio verticale: frecce a destra
        const float x = centre_x(value[0]) - 50, y = centre_y(std::min(value[1], value[3])) - 25;
        left = x - 269, top = y - 35;
        bubble.source = {0, 256, 224, 176};
        bubble.body = {left + 10, top + 7, 248, 168};
    } else {
        float x = 100, y = 350 + 50.0f * static_cast<float>(value[0]);  // incantesimo: il posto nell'elenco
        if (numbers > 1) {
            x = centre_x(numbers == 4 ? std::min(value[0], value[2]) : value[0]) - 25;
            y = centre_y(value[1]) - 50;
        }
        const bool pair = numbers == 4;
        left = x - (pair ? 94.0f : 34.0f), top = y - 145;
        bubble.source = {0, pair ? 0.0f : 128.0f, 256, 128};
        bubble.body = {left + 8, top + 10, 295, 116};
    }
    bubble.target = {left, top, 312, 183};
    return bubble;
}

void DrawBubble(port::Graphics& graphics, const Bubble& bubble) {
    // Il fumetto è reso più trasparente del 20% su richiesta dell'utente (2026-12-16); il testo resta pieno.
    graphics.Sheet(bubble.sheet, bubble.source, bubble.target, false, 0.8f);
    const int width = static_cast<int>(bubble.body.w) - 20;
    const int height = static_cast<int>(graphics.Wrap("font_speech", bubble.text, width).size()) *
                       graphics.LineHeight("font_speech");
    graphics.Draw(DrawText{"font_speech", bubble.text, static_cast<int>(bubble.body.x + bubble.body.w / 2) - width / 2,
                           static_cast<int>(bubble.body.y + (bubble.body.h - static_cast<float>(height)) / 2), width,
                           height + 10, kTextCenter});
}

// In battaglia la croce direzionale e i tasti vanno a cGameMenu (0x00112970), non al fuoco dei widget.
void PressInBattle(cGameMenu& menu, const std::string& key) {
    using Pad = cGameMenu::Pad;
    if (key == "up") menu.Move(0, -1);
    else if (key == "down") menu.Move(0, 1);
    else if (key == "left") menu.Move(-1, 0);
    else if (key == "right") menu.Move(1, 0);
    else if (key == "a") menu.Button(Pad::Confirm);
    else if (key == "b") menu.Button(Pad::Cancel);
    else if (key == "y") menu.Button(Pad::Help);
    else if (key == "left_bumper") menu.Button(Pad::HeroSpells);
    else if (key == "right_bumper") menu.Button(Pad::EnemySpells);
    else if (key == "start") menu.Button(Pad::Pause);
}

// Il tasto del pad, com'è chiamato nei file dei menu (`gp_button`). [Verificato] dalle icone di Skin_Gamepad: su
// PS2 `a` è la croce, `b` il triangolo, `x` il quadrato, `y` il cerchio.
void Press(cMenuStack& stack, const std::string& key) {
    if (key == "up" || key == "down" || key == "left" || key == "right") {
        stack.Move(key);
    } else if (!stack.Button(key) && key == "a" && !dynamic_cast<cSelectRuneMenu*>(stack.Top())) {
        // [Verificato in gioco dall'utente] le rune si scelgono solo con quadrato: croce non preme le righe.
        stack.Activate();
    }
}

// [Letta] 0x00134050: la leva analogica (in millesimi) in unità di spinta; la croce ne vale sei.
// La vibrazione ([Letto] 0x0022d988: forza da 0 a 1 e millisecondi) che accompagna i suoni del tabellone: gemme che
// atterrano (0x001a73b0), premi di una linea (0x001acd38) e mana prosciugato (0x001a9e78).
void Feel(const std::string& tag) {
    float strength = 0;
    Uint32 milliseconds = 500;
    if (tag.starts_with("snd_stopgem")) strength = 0.25f, milliseconds = 300;
    else if (tag == "snd_manadrain") strength = 1.0f;
    else if (tag == "snd_earth" || tag == "snd_fire" || tag == "snd_air" || tag == "snd_water" || tag == "snd_gold" ||
             tag == "snd_xp" || tag == "snd_damage") {
        strength = 0.3f;
    }
    if (strength <= 0) return;
    int count = 0;
    SDL_JoystickID* ids = SDL_GetGamepads(&count);
    const auto power = static_cast<Uint16>(strength * 65535);
    for (int i = 0; ids && i < count; ++i) {
        if (SDL_Gamepad* pad = SDL_GetGamepadFromID(ids[i])) SDL_RumbleGamepad(pad, power, power, milliseconds);
    }
    SDL_free(ids);
}

float StickUnits(Sint16 axis) {
    const int value = axis * 1000 / 32767;
    static constexpr int kSteps[] = {250, 350, 450, 550, 650, 800};
    static constexpr int kUnits[] = {1, 2, 3, 5, 6, 7};
    int units = 0;
    for (int i = 0; i < 6; ++i) {
        if (std::abs(value) > kSteps[i]) units = kUnits[i];
    }
    return static_cast<float>(value < 0 ? -units : units);
}

// La spinta tenuta ora su tastiera e pad.
SDL_FPoint HeldDirection(const std::vector<SDL_Gamepad*>& pads, const port::KeyBindings& bindings) {
    const bool* keys = SDL_GetKeyboardState(nullptr);
    const auto down = [&](SDL_Scancode arrow, std::size_t direction) {
        return keys[arrow] || bindings.Held(direction, keys) ? 6.0f : 0.0f;
    };
    SDL_FPoint push{down(SDL_SCANCODE_RIGHT, 3) - down(SDL_SCANCODE_LEFT, 2),
                    down(SDL_SCANCODE_DOWN, 1) - down(SDL_SCANCODE_UP, 0)};
    for (SDL_Gamepad* pad : pads) {
        const auto held = [pad](SDL_GamepadButton button) { return SDL_GetGamepadButton(pad, button) ? 6.0f : 0.0f; };
        push.x += held(SDL_GAMEPAD_BUTTON_DPAD_RIGHT) - held(SDL_GAMEPAD_BUTTON_DPAD_LEFT) +
                  StickUnits(SDL_GetGamepadAxis(pad, SDL_GAMEPAD_AXIS_LEFTX));
        push.y += held(SDL_GAMEPAD_BUTTON_DPAD_DOWN) - held(SDL_GAMEPAD_BUTTON_DPAD_UP) +
                  StickUnits(SDL_GetGamepadAxis(pad, SDL_GAMEPAD_AXIS_LEFTY));
    }
    return push;
}

std::string ButtonName(SDL_GamepadButton button) {
    switch (button) {
        case SDL_GAMEPAD_BUTTON_DPAD_UP: return "up";
        case SDL_GAMEPAD_BUTTON_DPAD_DOWN: return "down";
        case SDL_GAMEPAD_BUTTON_DPAD_LEFT: return "left";
        case SDL_GAMEPAD_BUTTON_DPAD_RIGHT: return "right";
        case SDL_GAMEPAD_BUTTON_SOUTH: return "a";
        case SDL_GAMEPAD_BUTTON_EAST: return "y";
        case SDL_GAMEPAD_BUTTON_WEST: return "x";
        case SDL_GAMEPAD_BUTTON_NORTH: return "b";
        case SDL_GAMEPAD_BUTTON_BACK: return "back";
        case SDL_GAMEPAD_BUTTON_START: return "start";
        case SDL_GAMEPAD_BUTTON_LEFT_SHOULDER: return "left_bumper";
        case SDL_GAMEPAD_BUTTON_RIGHT_SHOULDER: return "right_bumper";
        default: return "";
    }
}

// `analysis/` nella cartella corrente o, risalendo, sopra quella dell'eseguibile (avvio con doppio clic o dall'IDE).
std::filesystem::path FindData() {
    std::error_code error;
    const char* base = SDL_GetBasePath();
    for (std::filesystem::path folder : {std::filesystem::current_path(error),
                                         std::filesystem::path(reinterpret_cast<const char8_t*>(base ? base : ""))}) {
        while (!folder.empty()) {
            if (std::filesystem::exists(folder / "analysis/pak", error)) return folder / "analysis";
            if (folder == folder.parent_path()) break;
            folder = folder.parent_path();
        }
    }
    return {};
}

// Disegna le schermate dalla prima aperta all'ultima; il widget col fuoco è evidenziato.
// Dove va in 16:9 un pezzo di GameMenu, dal suo angolo 4:3.
void PlaceInBattle(int& x, int& y) {
    if (y == 654) {  // str_turn, sotto il titolo dello scontro
        x += static_cast<int>(port::wide::kCentre), y = 709;
    } else if (y == 686) {  // L1 e R1
        x = x < 512 ? 316 : 1013, y = 688;
    } else if (y >= 72 && y <= 90 && x >= 303 && x < 721) {  // il tempo del turno, sotto il segnalino
        x += x < 512 ? -17 : 354, y += 213;
    } else {
        const SDL_FPoint at = port::wide::Place(static_cast<float>(x), static_cast<float>(y));
        x = static_cast<int>(at.x), y = static_cast<int>(at.y);
    }
}

// Dove va in 16:9 un pezzo di MapMenu: i due riquadri in alto vanno verso gli angoli (la barra col titolo non c'è).
void PlaceOnMap(int& x, int& y) {
    if (y >= 300) return;
    x += x >= 470 ? static_cast<int>(port::wide::kShift) + 32 : -28;
    y -= 30;
}

// Vero se sopra la mappa ci sono al più finestre piccole: le schermate intere restano in 4:3.
bool MapInSight(cMenuStack& stack, const std::vector<std::string>& open) {
    bool above = false;
    for (const std::string& name : open) {
        cSageMenu* menu = stack.Find(name);
        if (!menu) continue;
        if (name == "MapMenu") above = true;
        else if (above && menu->Layout().Width() >= 1024) return false;
    }
    return above;
}

// Dove va in 16:9 un pezzo dei minigiochi: le colonne ai bordi, titolo sopra la griglia e obiettivo sotto.
void PlaceOnPuzzle(DrawCommand& command, bool capture) {
    int& x = command.is_text ? command.text.x : command.image.x;
    int& y = command.is_text ? command.text.y : command.image.y;
    if (command.is_text && (y == 614 || y == 642)) {  // str_help, più largo
        x = 333, y = 682, command.text.width = 700;
    } else if (command.is_text && x == 256) {  // str_capture, il titolo
        x += static_cast<int>(port::wide::kCentre), y = capture ? 72 : y - 14;
    } else if (x >= 660) {
        x += static_cast<int>(port::wide::kShift);
    } else if (port::wide::InGrid(static_cast<float>(x), static_cast<float>(y))) {
        PlaceInBattle(x, y);
    }
}

void Render(cMenuStack& stack, const std::vector<std::string>& open, port::Graphics& graphics,
            cSageMenu*& drawing, const std::filesystem::path& assets, const std::vector<SaveHero>& heroes,
            const std::string& open_list, const std::function<void(cSageMenu&)>& above = {}, float shift = 0,
            const std::array<float, 2>* box_fade = nullptr) {
    for (const std::string& name : open) {
        cSageMenu* menu = stack.Find(name);
        if (!menu) continue;
        drawing = menu;  // per le grafiche che leggono i suoi dati
        if (const auto* opponents = dynamic_cast<const cChooseOpponentMenu*>(menu)) {
            if (const Opponent* chosen = opponents->Chosen()) {
                graphics.SetBitmap("bmp_enemyportrait", port::MonsterPortrait(assets, chosen->monster->code));
            }
        }
        if (const auto* info = dynamic_cast<const cMonsterInfoMenu*>(menu)) {
            graphics.SetBitmap("bmp_charportrait1", port::MonsterPortrait(assets, info->monster()));
        }
        if (const auto* level = dynamic_cast<const cLevelUpMenu*>(menu)) {
            const std::u16string& portrait = heroes.at(static_cast<std::size_t>(level->hero())).portrait;
            graphics.SetBitmap("bmp_levelupportraits", std::string(portrait.begin(), portrait.end()));
        }
        if (const auto* temple = dynamic_cast<const cBuyStatsMenu*>(menu)) {
            const std::u16string& portrait = heroes.at(static_cast<std::size_t>(temple->hero())).portrait;
            graphics.SetBitmap("bmp_listportraits", std::string(portrait.begin(), portrait.end()));  // percorso ASCII
        }
        if (const auto* create = dynamic_cast<const cCreateHeroMenu*>(menu)) {
            graphics.SetBitmap("bmp_portraits", create->PortraitFile());
        }
        for (const Widget& widget : menu->Layout().Widgets()) {
            Widget* found = menu->Layout().Find(widget.name);
            if (found->state == WidgetState::Pressed) continue;
            found->state = menu == stack.Top() && widget.name == menu->Focus() ? WidgetState::Highlighted
                                                                              : WidgetState::Normal;
        }
        // Le righe dell'inventario le scrive l'elenco (port/Lists): alle caselle resta il quadratino.
        if (dynamic_cast<const cHeroDetailsMenu*>(menu)) {
            for (int i = 0; i < cHeroDetailsMenu::kRows; ++i) {
                if (Widget* box = menu->Layout().Find("chk_" + std::to_string(i))) {
                    box->text.clear();
                    box->state = WidgetState::Normal;  // la riga scelta è segnata dalla barra, non dalla casella
                }
            }
        }
        if (dynamic_cast<const cShopMenu*>(menu)) {
            for (int i = 0; i < cShopMenu::kRows; ++i) {  // [Verificato in gioco] come sopra
                Widget* button = menu->Layout().Find("butt_buy" + std::to_string(i));
                if (button && button->enabled) button->state = WidgetState::Normal;
            }
        }
        if (dynamic_cast<const cBuyStatsMenu*>(menu)) {
            for (int i = 0; i < 7; ++i) {  // [Verificato in gioco] come sopra
                Widget* button = menu->Layout().Find("butt_skill" + std::to_string(i));
                if (button && button->enabled) button->state = WidgetState::Normal;
            }
        }
        // La barra luminosa segue l'abilità scelta; nel file parte 4 punti sopra il primo pulsante nel Tempio e alla
        // stessa altezza nel passaggio di livello ([Ipotesi] per quest'ultimo).
        const bool temple = dynamic_cast<const cBuyStatsMenu*>(menu) != nullptr;
        if ((temple || dynamic_cast<const cLevelUpMenu*>(menu)) && menu->Focus().rfind("butt_skill", 0) == 0) {
            const Widget* button = menu->Layout().Find(menu->Focus());
            Widget* glow = menu->Layout().Find("icon_selglow");
            if (button && glow) glow->y = button->y - (temple ? 4 : 0);
        }
        // La tendina aperta lascia il suo pulsante nello stato normale ([Verificato in gioco]).
        if (!open_list.empty()) {
            if (Widget* list = menu->Layout().Find(open_list)) list->state = WidgetState::Normal;
        }
        const auto draw_cursor = [&](const cCreateHeroMenu& create) {
            const Widget* field = menu->Layout().Find("edit_name");
            if (!field || !create.editing()) return;
            // [Verificato in gioco] il riquadro sotto la lettera corrente, largo quanto lei (almeno 8).
            const std::string& text = field->text;
            std::size_t last = text.size() - 1;
            while (last > 0 && (static_cast<unsigned char>(text[last]) & 0xc0) == 0x80) --last;  // UTF-8
            const std::string before = text.substr(0, last), letter = text.substr(last);
            const int shift = 2 * std::atoi(field->Attribute("buttonx").c_str()) +
                              std::atoi(field->Attribute("buttonwidth").c_str());
            const int x = menu->Layout().X() + field->x + shift + std::atoi(field->Attribute("textx").c_str()) +
                          graphics.Advance(field->font, before);
            graphics.Draw(DrawImage{"img_editor_blink", x, menu->Layout().Y() + field->y + 5,
                                    std::max(graphics.Width(field->font, letter), 8), 40});
        };
        // In 16:9 le schermate restano al centro; i pezzi di GameMenu seguono la battaglia.
        const auto* minigame = dynamic_cast<const cPuzzleMenu*>(menu);
        const bool board = shift > 0 && (minigame || dynamic_cast<const cGameMenu*>(menu));
        const bool on_map = shift > 0 && menu->Name() == "MapMenu";
        graphics.SetTransform(1, board || on_map ? 0 : shift);
        for (DrawCommand command : menu->Layout().Draw()) {
            if (on_map) {
                // Il riquadro sotto cui stanno il cursore o l'eroe lascia vedere la mappa.
                const int cx = command.is_text ? command.text.x : command.image.x;
                const int cy = command.is_text ? command.text.y : command.image.y;
                const bool boxed = cy < 300 && (command.is_text || command.image.height < 600);
                const bool right = cx >= 470;
                if (cy >= 660 && cx < 300) continue;  // «Menu START»: tolto su richiesta dell'utente
                graphics.SetFade(boxed && box_fade ? (*box_fade)[right] : 1);
                if (command.is_text) {
                    PlaceOnMap(command.text.x, command.text.y);
                } else if (command.image.tag == "img_border_top_xbox") {
                    continue;
                } else if (command.image.height < 600) {  // non i livelli della mappa
                    PlaceOnMap(command.image.x, command.image.y);
                }
            }
            if (board && minigame) {
                PlaceOnPuzzle(command, dynamic_cast<const cCaptureMenu*>(menu) != nullptr);
            } else if (board) {
                if (command.is_text) PlaceInBattle(command.text.x, command.text.y);
                else PlaceInBattle(command.image.x, command.image.y);
            }
            if (command.is_text) {
                // Il cursore del nome sta sotto le lettere.
                if (const auto* create = dynamic_cast<const cCreateHeroMenu*>(menu)) {
                    const Widget* field = menu->Layout().Find("edit_name");
                    if (field && command.text.text == field->text) draw_cursor(*create);
                }
                graphics.Draw(command.text);
            } else {
                graphics.Draw(command.image);
            }
        }
        graphics.SetFade();
        graphics.SetTransform(1, on_map ? 0 : shift);
        port::DrawScrollbar(graphics, *menu);
        if (above) above(*menu);
        graphics.SetTransform();
    }
}

// L'ordine di apertura: la pila non lo espone, lo si tiene qui.
void Track(cMenuStack& stack, std::vector<std::string>& open) {
    std::erase_if(open, [&stack](const std::string& name) { return !stack.Find(name); });
    // Anche quelle aperte da un'altra mentre si apriva, che non sono mai state in cima.
    for (const std::string& name : stack.Names()) {
        if (std::find(open.begin(), open.end(), name) != open.end()) continue;
        open.push_back(name);
        SDL_LogDebug(SDL_LOG_CATEGORY_APPLICATION, "schermata %s", name.c_str());
    }
}

}  // namespace

int main(int argc, char** argv) {
    std::filesystem::path data_folder, save_file, saves_folder, install_image;
    std::string keys, shot;
    for (int i = 1; i + 1 < argc; i += 2) {
        const std::string option = argv[i];
        if (option == "--data") data_folder = argv[i + 1];
        if (option == "--save") save_file = argv[i + 1];
        if (option == "--saves") saves_folder = argv[i + 1];
        if (option == "--install") install_image = argv[i + 1];  // prove: il primo avvio con questo file
        if (option == "--keys") keys = argv[i + 1];
        if (option == "--shot") shot = argv[i + 1];
    }
    const bool data_given = !data_folder.empty();
    if (!data_given) data_folder = FindData();
    if (!SDL_Init(SDL_INIT_VIDEO | SDL_INIT_GAMEPAD)) {
        SDL_Log("SDL: %s", SDL_GetError());
        return 1;
    }
    SDL_Window* window = nullptr;
    SDL_Renderer* renderer = nullptr;
    const SDL_WindowFlags flags = SDL_WINDOW_RESIZABLE | (shot.empty() ? 0 : SDL_WINDOW_HIDDEN);
    if (!SDL_CreateWindowAndRenderer("Wargstone", kWidth, kHeight, flags, &window, &renderer)) {
        SDL_Log("SDL: %s", SDL_GetError());
        return 1;
    }
    SDL_SetRenderVSync(renderer, 1);
    SDL_SetRenderLogicalPresentation(renderer, kWidth, kHeight, SDL_LOGICAL_PRESENTATION_LETTERBOX);
    SDL_Texture* page =
        SDL_CreateTexture(renderer, SDL_PIXELFORMAT_RGBA32, SDL_TEXTUREACCESS_TARGET,
                          static_cast<int>(port::wide::kWidth), kHeight);  // larga quanto il 16:9

    int result = 0;
    {
        // La lingua del sistema, finché non se ne sceglie una dal menu F1.
        port::Language() = port::SystemLanguage();
        bool language_chosen = false;
        // Primo avvio: senza `analysis/` e senza `--data` valgono i dati installati accanto ai salvataggi; se non ci sono
        // ancora, la finestra li prepara dal disco di chi gioca. Non si installa mai sopra una cartella che ne ha già.
        std::error_code missing;
        if (data_folder.empty() || (data_given && !std::filesystem::exists(data_folder / "pak", missing))) {
            if (!data_given) {
                std::filesystem::path own = saves_folder;
                if (own.empty() && shot.empty()) {
                    if (char* pref = SDL_GetPrefPath("Wargstone", "Wargstone")) {
                        own = std::filesystem::path(reinterpret_cast<const char8_t*>(pref)) / "saves";
                        SDL_free(pref);
                    }
                }
                data_folder = own.empty() ? std::filesystem::path("data") : own.parent_path() / "data";
            }
            if (!port::HasGameData(data_folder)) {
                const char* base = SDL_GetBasePath();
                const std::filesystem::path logo =
                    std::filesystem::path(reinterpret_cast<const char8_t*>(base ? base : "")) / "logo.png";
                if (!port::RunSetup(window, renderer, {data_folder, logo, install_image, shot})) {
                    SDL_Quit();
                    return 0;
                }
                if (!shot.empty()) {  // la prova finisce con la schermata dell'installazione
                    SDL_Quit();
                    return 0;
                }
            }
        }
        if (shot.empty()) {
            std::ifstream in(data_folder / "save/port/settings.txt");
            for (std::string word; in >> word;) {
                if (word != "language" || !(in >> word)) continue;
                for (std::size_t i = 0; i < port::kLanguages.size(); ++i) {
                    if (word == port::kLanguages[i].folder) port::Language() = i, language_chosen = true;
                }
            }
        }
        port::Graphics graphics(renderer, data_folder);
        auto data = std::make_unique<Data>();
        if (!page || !graphics.Load() || !data->Load(data_folder / "pak")) {
            SDL_ShowSimpleMessageBox(SDL_MESSAGEBOX_ERROR, "Wargstone",
                                     port::Tr("Game data not found: use --data with the folder holding pak/ and png/.").c_str(),
                                     nullptr);
            result = 1;
        } else {
            // Con --shot si legge e si scrive solo nella cartella di --saves.
            if (saves_folder.empty() && shot.empty()) {
                if (char* pref = SDL_GetPrefPath("Wargstone", "Wargstone")) {
                    saves_folder = std::filesystem::path(reinterpret_cast<const char8_t*>(pref)) / "saves";
                    SDL_free(pref);
                } else {
                    SDL_Log("cartella dei salvataggi: %s", SDL_GetError());
                }
            }
            if (!saves_folder.empty()) data->store.emplace(saves_folder);
            // Da importare: la copia scritta finora dal programma, se c'è, altrimenti quella estratta dalla memory card.
            if (save_file.empty()) {
                const std::filesystem::path own = data_folder / "save/port/BESLES-54995";
                save_file = std::filesystem::exists(own) ? own : data_folder / "save/user/BESLES-54995/BESLES-54995";
            }
            // Le impostazioni stanno in un file nostro accanto al salvataggio (il gioco le tiene sulla memory card).
            const std::filesystem::path settings = data_folder / "save/port/settings.txt";
            std::string stored_hero;  // l'ultimo eroe usato, in UTF-8, sulla sua riga
            // Le opzioni del porting (menu F1), nello stesso file.
            bool fullscreen = false, vsync = true, intro_movies = true;
            bool wide = shot.empty();  // si parte in 16:9; le schermate di prova restano in 4:3, come l'originale
            // Velocità delle animazioni sul tabellone (battaglie e minigiochi): il timer del turno non cambia.
            static constexpr double kSpeeds[] = {1, 1.5, 2};
            int speed = 0;
            // Rendering migliorato: la pagina si disegna alla risoluzione della finestra invece che a 1024x768.
            bool enhanced = true;
            float scale = 1;  // punti della pagina per punto del gioco
            // Scheda «Migliorie»: dialoghi in 16:9 spenti, con i fondi del disco o con quelli ingranditi.
            int dialogs = 0;
            int dialogs_before = 0;  // la scelta a cui tornare se la rimasterizzazione non va a buon fine
            bool trail = shot.empty();  // «Migliorie»: percorso come scia di luci; acceso, tranne nelle prove
            // Suggerimento di mossa: spento, o dopo tanti secondi senza tasti nel proprio turno.
            static constexpr double kHintAfter[] = {0, 5, 10};
            int hint = 0;
            double hint_idle = 0;
            port::KeyBindings bindings;
            if (shot.empty()) {
                std::ifstream in(settings);
                cOptionsManager& options = data->game.options;
                for (std::string key; in >> key;) {
                    if (key == "language") {  // già letta sopra
                        in >> key;
                        continue;
                    }
                    if (key == "hero") {
                        std::getline(in >> std::ws, stored_hero);
                        continue;
                    }
                    int value = 0;
                    if (!(in >> value)) break;
                    if (key == "music") options.music_volume = std::clamp(value, 0, 5);
                    if (key == "sfx") options.sfx_volume = std::clamp(value, 0, 5);
                    if (key == "tutorials") data->game.tutorials = value != 0;
                    if (key == "rumble") options.rumble = value != 0;
                    if (key == "difficulty") data->game.difficulty = std::clamp(value, 0, 2);
                    if (key == "timelimit") data->game.time_limit = std::clamp(value, 0, 4);
                    if (key == "duellimit") data->game.duel_time_limit = std::clamp(value, 0, 7);
                    if (key == "fullscreen") fullscreen = value != 0;
                    if (key == "vsync") vsync = value != 0;
                    if (key == "movies") intro_movies = value != 0;
                    if (key == "wide") wide = value != 0;
                    if (key == "enhanced") enhanced = value != 0;
                    if (key == "dialogs") dialogs = std::clamp(value, 0, 2);
                    if (key == "trail") trail = value != 0;
                    if (key == "speed") speed = std::clamp(value, 0, 2);
                    if (key == "hint") hint = std::clamp(value, 0, 2);
                    if (key == "instanttext") data->game.instant_text = value != 0;
                    for (std::size_t i = 0; i < port::kBindings.size(); ++i) {
                        if (key == port::kBindings[i].setting) bindings.Assign(i, static_cast<SDL_Keycode>(value));
                    }
                }
            }
            const auto save_settings = [&] {
                if (!shot.empty()) return;
                std::error_code error;
                std::filesystem::create_directories(settings.parent_path(), error);
                std::ofstream out(settings);
                const cOptionsManager& options = data->game.options;
                out << "music " << options.music_volume << "\nsfx " << options.sfx_volume << "\ntutorials "
                    << data->game.tutorials << "\nrumble " << options.rumble << "\n"
                    << "difficulty " << data->game.difficulty << "\ntimelimit " << data->game.time_limit
                    << "\nduellimit " << data->game.duel_time_limit << "\n"
                    << "fullscreen " << fullscreen << "\nvsync " << vsync << "\nmovies " << intro_movies << "\nwide "
                    << wide << "\ndialogs " << dialogs << "\ntrail " << trail << "\nenhanced " << enhanced << "\nspeed " << speed << "\nhint " << hint << "\ninstanttext "
                    << data->game.instant_text << "\n";
                for (std::size_t i = 0; i < port::kBindings.size(); ++i) {
                    out << port::kBindings[i].setting << ' ' << bindings.Key(i) << '\n';
                }
                if (language_chosen) out << "language " << port::LanguageFolder() << "\n";
                if (!data->game.last_hero.empty()) out << "hero " << Utf8(data->game.last_hero) << "\n";
            };
            const auto apply_fullscreen = [&] {
                if (!SDL_SetWindowFullscreen(window, fullscreen)) SDL_Log("schermo intero: %s", SDL_GetError());
                else if (fullscreen) SDL_HideCursor();
                else SDL_ShowCursor();
            };
            // La finestra prende la forma del formato scelto; le schermate 4:3 vi stanno al centro.
            const auto apply_wide = [&] {
                if (!shot.empty() || fullscreen || (SDL_GetWindowFlags(window) & SDL_WINDOW_MAXIMIZED)) return;
                SDL_SetWindowSize(window, wide ? static_cast<int>(port::wide::kWidth) : kWidth, kHeight);
            };
            if (wide) {
                apply_wide();
                if (shot.empty()) SDL_SetWindowPosition(window, SDL_WINDOWPOS_CENTERED, SDL_WINDOWPOS_CENTERED);
            }
            if (fullscreen) apply_fullscreen();
            int page_width = kWidth;  // la parte della pagina usata dall'ultimo fotogramma
            SDL_SetRenderVSync(renderer, vsync ? 1 : 0);
            data->LoadHeroes(save_file);
            for (const SaveHero& hero : data->game.heroes) {  // se non c'è più, resta il primo
                if (Utf8(hero.name) == stored_hero) data->game.last_hero = hero.name;
            }
            std::u16string written_hero = data->game.last_hero;
            // Porting: i fondi ingranditi stanno accanto ai salvataggi, generati da quelli del disco.
            port::Remaster remaster;
            const char* base = SDL_GetBasePath();
            remaster.Setup({std::filesystem::path(reinterpret_cast<const char8_t*>(base ? base : "")) / "upscaler",
                            data_folder / "upscaler",
                            saves_folder.empty() ? std::filesystem::path() : saves_folder.parent_path() / "upscaler"},
                           saves_folder.empty() ? std::filesystem::path() : saves_folder.parent_path() / "upscaler",
                           data_folder / "png/Assets/Conversations",
                           saves_folder.empty() ? std::filesystem::path()
                                                : saves_folder.parent_path() / "remaster/Conversations");
            port::ItemIcons item_icons = port::LoadIcons(data_folder / "pak/Assets/Items");
            for (const ShopItem& item : data->items) item_icons.emplace(item.code, item.icon);  // anche i forgiati
            cSageMenu* drawing = nullptr;
            port::Campaign* campaign_shown = nullptr;
            double monster_shown = 0;  // secondi da quando è aperta la scheda del mostro
            std::optional<std::pair<Building, float>> built;  // edificio appena eretto e secondi trascorsi
            std::unique_ptr<port::Puzzle> puzzle;
            const cHeadToHeadMenu* duel_shown = nullptr;  // la scheda mostra gli eroi scelti per la sfida
            graphics.SetUserDraw([&](const std::string& tag, const SDL_FRect& target) {
                if (drawing && port::DrawList(graphics, tag, target, *drawing, data->game, item_icons)) {
                    return true;
                }
                if (tag == "img_grid" && puzzle) {
                    if (const auto* game = dynamic_cast<const cPuzzleMenu*>(drawing)) {
                        puzzle->Draw(graphics, target, *game);
                        return true;
                    }
                }
                // Il disegno della battaglia sta sotto le schermate (port::Battle).
                for (const char* name : {"img_grid", "img_gamechar0", "img_gamechar1", "img_tmsg", "img_pmsg",
                                         "img_psys", "img_help_gm", "img_help_sp"}) {
                    if (tag == name) return true;
                }
                // La mappa sta sotto le schermate (port::Campaign).
                if (tag == "img_campaign_map" || tag == "img_tmsg_map" || tag == "img_campaignpopup" ||
                    tag == "img_conversationbg") {
                    return true;
                }
                // Il rotolo dei messaggi delle missioni ([Ipotesi] fermo, senza l'apertura animata).
                if (tag == "img_openingscroll") {
                    // [Letto] 0x0013f258: a rotolo aperto un pezzo solo, al centro dello schermo.
                    graphics.Sheet("Assets/Graphics/Scroll.png", {0, 0, 176.5f, 128}, {256, 229, 512, 371});  // immagine a metà
                    return true;
                }
                if (tag == "img_questreward") {
                    // [Letto] 0x00142028 e 0x00141828: righe ogni 28 punti, centrate; fondo e icona di 24 punti.
                    const auto* reward = dynamic_cast<const cQuestRewardMenu*>(drawing);
                    if (!reward) return true;
                    const char* const sheet = "Assets/Skin/Skin_Dialogs_Character.png";
                    int widest = 0;
                    for (const RewardRow& row : reward->Rows()) {
                        widest = std::max(widest, graphics.Width("font_system", row.text) + 34);
                    }
                    const float x = target.x + static_cast<float>(130 - widest / 2);
                    float y = target.y + 2;
                    for (const RewardRow& row : reward->Rows()) {
                        const SDL_FRect area{x, y, 24, 24};
                        graphics.Sheet(sheet, {469, 193, 24, 24}, area);
                        const auto icon = item_icons.find(row.code);
                        if (row.kind == RewardRow::Kind::Item && icon != item_icons.end()) {
                            graphics.Sheet("Assets/Graphics/Items.png",
                                           {icon->second % 10 * 50.f, icon->second / 10 * 50.f, 50, 50}, area);
                        } else if (row.kind != RewardRow::Kind::Item) {
                            const float top = row.kind == RewardRow::Kind::Gold ? 218.f
                                              : row.kind == RewardRow::Kind::Experience ? 243.f : 268.f;
                            graphics.Sheet(sheet, {469, top, 24, 24}, area);
                        }
                        graphics.Text("font_system", row.text, static_cast<int>(x) + 34, static_cast<int>(y) - 2);
                        y += 28;
                    }
                    return true;
                }
                if (tag == "img_mimpics") {
                    // [Verificato] 0x00139e90: il mostro due volte a 350 punti in basso, a destra specchiato; entra in
                    // scorrimento per un secondo.
                    const auto* info = dynamic_cast<const cMonsterInfoMenu*>(drawing);
                    if (!info) return true;
                    const std::string portrait = port::MonsterPortrait(data_folder / "pak/Assets", info->monster());
                    const float offset = 350 * static_cast<float>(std::max(0.0, 1 - monster_shown));
                    graphics.Sheet(portrait, {0, 0, 256, 256}, {-offset, kHeight - 350, 350, 350});
                    graphics.Sheet(portrait, {0, 0, 256, 256}, {kWidth - 350 + offset, kHeight - 350, 350, 350}, true);
                    return true;
                }
                if (tag == "img_citybuildeffect") {
                    if (!built || !drawing) return true;
                    const float scale = BuildEffect::Scale(built->second);
                    graphics.SetFade(BuildEffect::Alpha(built->second));
                    for (const char* name : cCityMenu::Pictures(built->first)) {
                        const Widget* figure = drawing->Layout().Find(name);
                        if (!figure) continue;
                        const SDL_FPoint source = graphics.SourceSize(figure->graphic);
                        const auto place = BuildEffect::Place(
                            drawing->Layout().X() + figure->x, drawing->Layout().Y() + figure->y,
                            static_cast<int>(source.x), static_cast<int>(source.y), scale);
                        graphics.Draw(DrawImage{figure->graphic, place.x, place.y, place.width, place.height});
                    }
                    graphics.SetFade();
                    return true;
                }
                if (tag == "img_questpic") {
                    if (campaign_shown) campaign_shown->DrawQuests(graphics, target);
                    return true;
                }
                const bool second = tag == "img_large_hero2";
                const bool large = second || tag == "img_large_hero";
                if (!large && tag != "img_small_hero") return false;
                const SaveHero* hero = port::CurrentHero(data->game);
                // Inventario e punti mostrano il loro eroe, che nella sfida a due può non essere quello corrente.
                int shown = -1;
                if (const auto* details = dynamic_cast<const cHeroDetailsMenu*>(drawing)) shown = details->hero();
                if (const auto* level = dynamic_cast<const cLevelUpMenu*>(drawing)) shown = level->hero();
                if (shown >= 0 && shown < static_cast<int>(data->game.heroes.size())) {
                    hero = &data->game.heroes[static_cast<std::size_t>(shown)];
                }
                if (duel_shown && drawing == duel_shown) {
                    const int index = duel_shown->Hero(second ? 1 : 0);
                    hero = index >= 0 && index < static_cast<int>(data->game.heroes.size())
                               ? &data->game.heroes[static_cast<std::size_t>(index)]
                               : nullptr;
                }
                if (!hero) return true;
                (large ? port::DrawHeroSheet : port::DrawHeroHeader)(graphics, data->game, *hero,
                                                                     static_cast<int>(target.x),
                                                                     static_cast<int>(target.y));
                return true;
            });
            cMenuStack stack(data->game, LoadFrom((data_folder / "pak/Assets/Screens/ps2").string()));
            std::vector<std::string> open;
            bool running = true;
            Session session;
            port::NameFile names[2];
            const auto load_names = [&] {
                const std::filesystem::path folder = data_folder / "pak" / port::LanguageFolder();
                names[0] = names[1] = port::NameFile{};
                names[0].Load((folder / "Standard.nam").string());
                names[1].Load((folder / "StandardFemale.nam").string());
            };
            load_names();
            std::mt19937 name_random(shot.empty() ? static_cast<unsigned>(SDL_GetPerformanceCounter()) : 1u);
            data->game.metrics = &graphics;
            data->game.random_name = [&](bool female) { return names[female ? 1 : 0].Make(name_random); };
            // Il nome dell'eroe nuovo si digita sulla tastiera (nel gioco c'è una tastiera a video).
            bool typing = false;  // si sta scrivendo il nome dell'eroe
            bool info = false;  // riquadro «Altre info» aperto
            struct {
                std::string widget;
                int chosen = 0;
            } drop;
            std::uint32_t seed = shot.empty() ? static_cast<std::uint32_t>(SDL_GetPerformanceCounter()) : 1;
            std::string single_focus;
            const auto open_single = [&] {
                session = {};
                open.clear();
                cSinglePlayerMenu::OpenOn(stack);
                if (!single_focus.empty() && stack.Top()) stack.Top()->SetFocus(single_focus);
                Track(stack, open);
            };
            // Con --shot niente audio.
            port::Audio audio;
            // Per le prove: SDL_AUDIO_DRIVER=dummy e SDL_LOGGING=app=debug mostrano che cosa suonerebbe.
            if ((shot.empty() || SDL_getenv("SDL_AUDIO_DRIVER")) && !audio.Open(data_folder)) SDL_Log("audio non disponibile: %s", SDL_GetError());
            // Musica secondo la situazione, con i volumi delle impostazioni.
            bool credits = false;  // i titoli di coda erano già aperti
            const auto hear = [&](double seconds) {
                audio.SetVolumes(data->game.options.music_volume, data->game.options.sfx_volume);
                MusicSituation music;
                // [Verificato] il tema iniziale parte già con la schermata del titolo.
                music.main_menu = stack.Find("MainMenu") != nullptr || stack.Find("SplashMenu") != nullptr;
                music.map_or_city = !session.battle && stack.Find("MapMenu") != nullptr;
                const auto* talk = dynamic_cast<cConversationMenu*>(stack.Top());
                music.conversation = talk != nullptr;
                if (talk) {
                    const auto& speakers = talk->Conversation().Characters();
                    audio.SetConversation({speakers[0].portrait, speakers[1].portrait});
                }
                if (session.battle && !session.reported) {
                    music.battle = MusicBattle{session.battle->Boss(), session.battle->LifeFraction(0),
                                               session.battle->LifeFraction(1)};
                }
                // [Letto] cCreditsMenu::vf19: chiede il tema di conversazione, che senza interlocutori è il predefinito.
                const bool rolling = dynamic_cast<cCreditsMenu*>(stack.Top()) != nullptr;
                if (rolling && !credits) {
                    audio.SetConversation({});
                    audio.RequestMusic(MusicState::ConversationTheme);
                }
                credits = rolling;
                audio.Update(music, seconds);
            };
            const auto close_all = [&] {
                while (cSageMenu* top = stack.Top()) stack.Close(top->Name());
                open.clear();
            };
            // Il titolo («premi per continuare») prende il posto delle schermate; chiuso, torna il menu principale.
            const auto open_splash = [&] {
                close_all();
                stack.Open(std::make_unique<cSplashMenu>([] {}));
                Track(stack, open);
            };
            std::optional<port::Battle::Lesson> next_lesson;  // le lezioni della battaglia di missione in arrivo
            // La battaglia prende il posto delle schermate.
            const auto begin_fight = [&](int index, const std::string& monster, const port::Battle::Opponent& opponent,
                                         const std::string& name, std::function<void(bool)> done,
                                         const std::string& title = "[BATTLE]", const SaveHero* handicap = nullptr,
                                         int first = -1) {
                if (index < 0 || index >= static_cast<int>(data->game.heroes.size())) return;
                const SaveHero& hero = data->game.heroes[static_cast<std::size_t>(index)];
                close_all();
                session = {};
                session.hero = index;
                session.done = std::move(done);
                const std::optional<port::Battle::Lesson> lesson = std::exchange(next_lesson, std::nullopt);
                session.battle = port::Battle::Create(data_folder, data->game, hero, monster, opponent, name, seed++,
                                                      handicap, lesson ? &*lesson : nullptr, first);
                if (!session.battle) {
                    SDL_Log("battaglia non preparata: %s", monster.c_str());
                    open_single();
                    return;
                }
                session.battle->SetSound([&](const std::string& tag) {
                    audio.Play(tag);
                    if (data->game.options.rumble) Feel(tag);
                });
                session.battle->SetTitle(data->game.Text(title));
                audio.Play("snd_battle");
                for (const MonsterData& found : data->monsters) {
                    if (found.code == monster) session.battle->SetBoss(found.boss);
                }
                stack.Open(std::make_unique<cGameMenu>(*session.battle, [&session] { session.menu_done = true; }));
                // [Ipotesi] il limite scelto nel menu (16, 12, 8 o 4 secondi) vale per tutte le battaglie.
                static constexpr int kTurnSeconds[5] = {0, 16, 12, 8, 4};
                session.battle->SetTurnSeconds(kTurnSeconds[std::clamp(data->game.time_limit, 0, 4)]);
                if (cSageMenu* menu = stack.Top()) {
                    // [Pianificato] tempo, suggerimento e segnalino del turno.
                    for (const char* widget : {"icon_hint", "icon_ltimebg", "icon_rtimebg", "icon_turnmarker1",
                                               "str_ltime", "str_rtime", "icon_turnmarker2", "icon_help_ly",
                                               "icon_help_ry", "str_help_ly",
                                               "str_help_ry", "butt_close", "butt_mini"}) {
                        if (Widget* found = menu->Layout().Find(widget)) found->visible = false;
                    }
                }
                // [Letto] 0x0010fa60: l'assedio e il custode di una runa si aprono con la loro spiegazione.
                // Sotto l'avviso la battaglia è ferma: le barre della vita si vedono già piene.
                if (title == "[SIEGE]" || name == data->game.Text("[RUNEKEEPER]")) session.battle->FillLife();
                if (title == "[SIEGE]") {
                    stack.Open(std::make_unique<cMessageMenu>("[SIEGE]", "[SIEGE_HELP]"));
                } else if (name == data->game.Text("[RUNEKEEPER]")) {
                    stack.Open(std::make_unique<cMessageMenu>("[RUNEKEEPER]", "[RUNE_HELP]"));
                }
                Track(stack, open);
            };
            port::Campaign* back_to_map = nullptr;
            // [Verificato in gioco dall'utente] dopo forgia, studio e addestramento si torna al menu della Cittadella.
            int citadel = -1;  // l'eroe di cui riaprirlo
            const auto back_to_citadel = [&] {
                if (citadel < 0) return;
                stack.Open(std::make_unique<cCityMenu>(std::exchange(citadel, -1)));
                Track(stack, open);
            };
            // Il gioco senza avversario prende il posto delle schermate; poi si torna da dove si era venuti.
            // Come rifare l'ultima prova («Riprova»): si esegue al giro successivo, fuori dalla finestra che lo chiede.
            std::function<void()> retry, pending_retry;
            const auto begin_puzzle = [&](std::unique_ptr<port::Puzzle> made, std::function<void(bool)> done) {
                if (!made) {
                    SDL_Log("prova non preparata");
                    return;
                }
                close_all();
                puzzle = std::move(made);
                // Ritratti e regole della schermata: il file indica immagini fisse che il gioco sostituisce.
                const int owner = puzzle->hero_index();
                if (owner >= 0 && owner < static_cast<int>(data->game.heroes.size())) {
                    const std::u16string& portrait = data->game.heroes[static_cast<std::size_t>(owner)].portrait;
                    graphics.SetBitmap("bmp_portraits", std::string(portrait.begin(), portrait.end()));  // ASCII
                }
                if (puzzle->capture()) {
                    graphics.SetBitmap("bmp_enemyportrait",
                                       port::MonsterPortrait(data_folder / "pak/Assets", puzzle->code()));
                } else {
                    graphics.SetBitmap("bmp_rules", puzzle->forge() ? "English\\Rules_ItemGame.png"
                                                                    : "English\\Rules_SpellGame.png");
                }
                const std::string key = puzzle->text_key();
                puzzle->SetUp(data_folder, [&](const std::string& tag) {
                    audio.Play(tag);
                    if (data->game.options.rumble) Feel(tag);
                });
                auto screen = puzzle->Menu([&, done = std::move(done)](bool won) {
                    if (back_to_map && back_to_map->active()) {
                        open.clear();
                        back_to_map->Resume();
                    } else {
                        open_single();
                    }
                    Track(stack, open);
                    back_to_citadel();
                    if (done) done(won);
                    data->Save();
                    Track(stack, open);
                });
                // Chi esce dalla pausa non vede gli avvisi di fine prova.
                screen->OnAbandon([&] { puzzle->SetAbandoned(); });
                // [Letto] 0x0012c9c0, 0x00152e68, 0x00102a68: «Vittoria!» con il suo messaggio, oppure «Sconfitta!» con
                // «Riprova» (croce) o «Fatto» (triangolo).
                cPuzzleMenu* shown = screen.get();
                shown->OnOver([&, shown](bool won) {
                    // [Letto] 0x00102a68, 0x0012c9c0, 0x00152e68: anche le prove chiedono il brano dell'esito.
                    audio.RequestMusic(won ? MusicState::Victory : MusicState::Defeat);
                    audio.Play(won ? "snd_victory" : "snd_defeat");
                    audio.Play(won ? "snd_voice_victory" : "snd_voice_defeat");
                    const std::string fail = puzzle->capture() ? "[CAPTURE_FAIL]"
                                             : puzzle->forge() ? "[FORGEITEMS_FAIL]"
                                                               : "[RESEARCHSPELLS_FAIL]";
                    // [Letto] 0x00102a68 e 0x0019b2d8: nella cattura riuscita il messaggio è il nome della creatura.
                    const std::string success = puzzle->capture() ? "[MONSTER_" + puzzle->code() + "_NAME]"
                                                : puzzle->forge() ? "[FORGEITEMS_SUCCESS]"
                                                                  : "[RESEARCHSPELLS_SUCCESS]";
                    if (won) {
                        stack.Open(std::make_unique<cMessageMenu>("[VICTORY]", success, [shown] { shown->Finish(true); }));
                    } else {
                        stack.Open(std::make_unique<cYesNoMenu>("[DEFEAT]", fail, [&, shown](bool again) {
                            if (again) pending_retry = retry;
                            else shown->Finish(false);
                        }, "[TRYAGAIN]", "[DONE]"));
                    }
                    Track(stack, open);
                });
                stack.Open(std::move(screen));
                // [Verificato in gioco] la forgia si apre con il riquadro dell'obiettivo; [Ipotesi] anche le altre due.
                // [Verificato in gioco] nello studio il riquadro non ha il titolo.
                const std::string title = key == "SPELLGAME" ? std::string() : "[" + key + "]";
                stack.Open(std::make_unique<cMessageMenu>(title, "[" + key + "_HELP]",
                                                          std::function<void()>{}, "SmallMessageMenu"));
                Track(stack, open);
            };
            const auto note = [&](const std::string& title, const std::string& text) {
                stack.Open(std::make_unique<cMessageMenu>(title, text));
                Track(stack, open);
            };
            const auto saved_hero = [&](int index) -> SaveHero& {
                return data->game.heroes.at(static_cast<std::size_t>(index));
            };
            std::function<bool(const std::string&)> open_tutorial;  // i suggerimenti, creati più avanti
            std::function<bool()> tutorial_shown;
            std::function<void()> after_screens;  // sync_tutorial
            std::optional<Bubble> bubble;
            std::function<void(int, std::string, std::function<void(bool)>)> capture_game;
            capture_game = [&](int index, std::string monster, std::function<void(bool)> done) {
                retry = [&, index, monster, done] { capture_game(index, monster, done); };
                begin_puzzle(port::Puzzle::Capture(data_folder, index, monster),
                             [&, index, monster, done](bool won) {
                                 const auto found = LoadMonsterData(
                                     (data_folder / "pak/Assets/Monsters" / (monster + ".xml")).string());
                                 if (won && found) saved_hero(index).AddCaptured(*found);
                                 if (done) done(won);
                             });
            };
            const auto capture = [&](int index, const std::string& monster, std::function<void(bool)> done) {
                capture_game(index, monster, std::move(done));
            };
            port::Campaign campaign({stack, data->game, data_folder, data->map, data->texts,
                                     [&] { data->Save(); }, begin_fight, capture,
                                     [&](const std::string& file) { audio.PlayFile(file); },
                                     [&](const std::string& tag) { audio.Play(tag); },
                                     [&](const BattleScript& script, const std::string& file) {
                                         next_lesson = port::Battle::Lesson{script, file, data->game.tutorials};
                                     },
                                     [&](const std::string& name) { return open_tutorial && open_tutorial(name); },
                                     [&] { return tutorial_shown && tutorial_shown(); }});
            back_to_map = &campaign;
            campaign_shown = &campaign;
            data->game.quest_status = [&campaign](int hero, const std::string& quest) {
                return campaign.Status(hero, quest);
            };
            data->game.quest_actions = [&campaign](int hero, const std::string& place) {
                return campaign.QuestActions(hero, place);
            };
            // Finita la battaglia della campagna si torna alla mappa.
            const auto resume = [&](bool won) {
                const auto done = std::move(session.done);
                session = {};
                open.clear();
                campaign.Resume();
                Track(stack, open);
                back_to_citadel();
                if (done) done(won);
                Track(stack, open);
            };
            const auto start_battle = [&](int index, std::string monster, bool scale) {
                if (index < 0 || index >= static_cast<int>(data->game.heroes.size())) return;
                const SaveHero& hero = data->game.heroes[static_cast<std::size_t>(index)];
                int level = hero.level;
                // [Ipotesi] per l'Azione rapida un mostro a caso fra quelli del livello dell'eroe. [Verificato in gioco]
                // il mostro combatte al suo livello base (tre casi su tre con un eroe di livello 29: 24, 26, 28).
                if (monster.empty()) {
                    std::vector<std::string> fitting;
                    for (const MonsterData& found : data->monsters) {
                        if (found.code != "MTUT" && !found.boss && found.min_level <= hero.level &&
                            hero.level <= found.max_level) {
                            fitting.push_back(found.code);
                        }
                    }
                    if (fitting.empty()) return;
                    monster = fitting[seed % fitting.size()];
                    scale = false;
                }
                if (!scale) {
                    for (const MonsterData& found : data->monsters) {
                        if (found.code == monster) level = found.base_level;
                    }
                }
                begin_fight(index, monster,
                            [monster, level](BattleSetup& setup) { return setup.Monster(monster, level); }, "", {});
            };
            const auto edit_name = [&](const auto& change) {
                stack.Run([&change](cSageMenu& menu) {
                    if (auto* create = dynamic_cast<cCreateHeroMenu*>(&menu)) change(*create);
                });
            };
            // I tasti del pad mentre si scrive il nome.
            const auto edit_key = [&](const std::string& key) {
                edit_name([&key](cCreateHeroMenu& create) {
                    if (key == "up") create.StepLetter(1);
                    else if (key == "down") create.StepLetter(-1);
                    else if (key == "right_bumper") create.Advance();
                    else if (key == "left_bumper") create.Erase();
                    else if (key == "a" || key == "b") create.EndEdit(key == "a");
                });
                if (key == "a" || key == "b") {
                    typing = false;
                    SDL_StopTextInput(window);
                }
            };
            const auto serve = [&] {
                for (const MenuRequest& request : stack.TakeRequests()) {
                    using Kind = MenuRequest::Kind;
                    // La battaglia abbandonata conta (nella sfida a due non provato: non si conta).
                    if ((request.kind == Kind::AbandonBattle || request.kind == Kind::LeaveGame) && session.battle &&
                        !session.battle->Duel()) {
                        session.battle->Abandon(saved_hero(session.hero));
                        data->Save();
                    }
                    // [Verificato in gioco] tornando al giocatore singolo è scelto il pulsante da cui si era partiti.
                    if (request.kind == Kind::InstantBattle) single_focus = "butt_instantaction";
                    else if (request.kind == Kind::ChosenBattle) single_focus = "butt_chooseopponent";
                    // [Verificato in gioco] uscendo dalla pausa di un addestramento si va alla mappa.
                    if (request.kind == Kind::AbandonBattle) citadel = -1;
                    if (request.kind == Kind::AbandonBattle && session.done) {
                        close_all();
                        resume(false);
                    } else if (request.kind == Kind::LeaveGame) {
                        campaign.Stop();
                        citadel = -1;
                        close_all();
                        // [Verificato in gioco] «Esci dal gioco» porta al menu principale.
                        stack.Open(std::make_unique<cMainMenu>());
                    } else if (request.kind == Kind::CaptureBattle) {
                        capture(request.hero, request.screen, {});
                    } else if (request.kind == Kind::StudySpell) {
                        citadel = request.hero;
                        const std::string code = request.screen;
                        const int index = request.hero;
                        retry = [&, code, index] {
                            auto study = port::Puzzle::Study(data_folder, saved_hero(index), code, seed++);
                            if (study) study->SetHero(index);
                            begin_puzzle(std::move(study), [&, code, index](bool won) {
                                if (won) saved_hero(index).Learn(code);
                            });
                        };
                        retry();
                    } else if (request.kind == Kind::ForgeItem) {
                        citadel = request.hero;
                        // La difficoltà si ritrova fra le combinazioni delle rune possedute.
                        const std::string code = request.screen;
                        const int index = request.hero;
                        int difficulty = 0;
                        std::string shown = code;
                        for (const auto& base : saved_hero(index).runes) {
                            for (const auto& modifier : saved_hero(index).runes) {
                                for (const auto& power : saved_hero(index).runes) {
                                    const auto recipe = data->runes.Craft(base, modifier, power);
                                    if (!recipe || recipe->item != code) continue;
                                    difficulty = recipe->difficulty;
                                    // [Ipotesi] il nome: oggetto di base e modifica, poi la potenza ("%s del Lago").
                                    const std::string key = "[RUNE_" + base + "_" + modifier + "_NAME]";
                                    const std::string item = data->game.Text(key);
                                    std::string full = data->game.Text("[RUNE_" + power + "_HELP]");
                                    const std::size_t at = full.find("%s");
                                    if (item != key && at != std::string::npos) shown = full.replace(at, 2, item);
                                }
                            }
                        }
                        // I testi sono UTF-8.
                        std::u16string name;
                        const char* next = shown.c_str();
                        for (Uint32 c = SDL_StepUTF8(&next, nullptr); c; c = SDL_StepUTF8(&next, nullptr)) {
                            name += static_cast<char16_t>(c);
                        }
                        const std::string power = data->game.Text("[ITEM_" + code + "_POWER]");
                        retry = [&, code, index, name, power, difficulty] {
                            begin_puzzle(port::Puzzle::Forge(index, name, power, difficulty, seed++),
                                         [&, code, index](bool won) {
                                             // Chi l'aveva già non ne riceve un altro.
                                             bool owned = false;
                                             for (const SaveEntry& item : saved_hero(index).inventory) {
                                                 owned = owned || item.code == code;
                                             }
                                             if (won && !owned) saved_hero(index).AddItem(code);
                                         });
                        };
                        retry();
                    } else if (request.kind == Kind::TrainMount) {
                        citadel = request.hero;
                        // [Ipotesi] si combatte contro il mostro della cavalcatura al livello raggiunto; vincendo sale
                        // di uno. [Pianificato] il limite di tempo per turno.
                        const std::string code = request.screen;
                        const int index = request.hero;
                        int level = 1;
                        for (const SaveEntry& mount : saved_hero(index).mounts) {
                            if (mount.code == code) level = static_cast<int>(mount.value & 0xffff);
                        }
                        const auto monster_data = LoadMonsterData(
                            (data_folder / "pak/Assets/Monsters" / (code + ".xml")).string());
                        const int foe = TrainingOpponentLevel(monster_data ? monster_data->base_level : 1, level);
                        begin_fight(index, code,
                                    [code, foe](BattleSetup& setup) { return setup.Monster(code, foe, true); }, "",
                                    [&, code, index](bool won) {
                                        if (!won) return;
                                        for (SaveEntry& mount : saved_hero(index).mounts) {
                                            if (mount.code != code) continue;
                                            ++mount.value;
                                            const std::string format = data->game.Text("[TRAINMOUNTS_SUCCESS]");
                                            std::string text = format;
                                            const std::size_t at = text.find("%d");
                                            if (at != std::string::npos) {
                                                text.replace(at, 2, std::to_string(mount.value & 0xffff));
                                            }
                                            note("[TRAINMOUNTS]", text);
                                        }
                                        data->Save();
                                    },
                                    "[TRAINMOUNTS]");
                        if (session.battle) session.battle->SetTurnSeconds(TrainingTurnSeconds(level));
                    } else if (campaign.Handle(request)) {
                        Track(stack, open);
                    } else if (request.kind == Kind::Quit) {
                        running = false;
                    } else if (request.kind == Kind::OpenScreen && request.screen == "Keyboard") {
                        typing = true;
                        edit_name([](cCreateHeroMenu& create) { create.BeginEdit(); });
                        SDL_StartTextInput(window);
                    } else if (request.kind == Kind::SaveSettings) {
                        save_settings();
                    } else if (request.kind == Kind::SaveHeroes) {
                        data->Save();
                    } else if (request.kind == Kind::StartDuel) {
                        const int count = static_cast<int>(data->game.heroes.size());
                        const int first = request.hero, second = request.opponent;
                        if (first < 0 || second < 0 || first >= count || second >= count) continue;
                        const SaveHero other = data->game.heroes[static_cast<std::size_t>(second)];
                        begin_fight(first, "",
                                    [&other](BattleSetup& setup) {
                                        std::optional<Combatant> rival = setup.Hero(other.Setup());
                                        if (rival) rival->index = 1;
                                        return rival;
                                    },
                                    Utf8(other.name), {}, "[MPBATTLE]",
                                    request.scale ? &other : nullptr,  // scale = handicap
                                    // Porting, su richiesta dell'utente: nella sfida comincia uno a caso.
                                    static_cast<int>(name_random() % 2));
                        if (session.battle) {
                            session.rival = second;
                            session.handicap = request.scale;
                            // Porting: la sfida ha il suo limite di tempo, con tre scelte in più.
                            static constexpr int kDuelSeconds[8] = {0, 16, 12, 8, 4, 20, 25, 30};
                            session.battle->SetTurnSeconds(kDuelSeconds[std::clamp(data->game.duel_time_limit, 0, 7)]);
                            session.battle->SetDuel(other, data->game.Text("[PROF_" + other.profession + "_NAME]"));
                        }
                    } else if (request.kind == Kind::InstantBattle) {
                        start_battle(request.hero, "", false);
                    } else if (request.kind == Kind::ChosenBattle) {
                        start_battle(request.hero, request.screen, request.scale);
                    } else if (request.kind == Kind::AbandonBattle) {
                        close_all();
                        open_single();
                    } else {
                        SDL_Log("richiesta non ancora eseguita: %d %s", static_cast<int>(request.kind),
                                request.screen.c_str());
                    }
                }
                // Senza altre schermate: dopo la battaglia al giocatore singolo, altrimenti al menu principale.
                if (session.reported && session.battle && session.battle->Duel() &&
                    (!stack.Top() || dynamic_cast<cMainMenu*>(stack.Top()))) {
                    // Porting, su richiesta dell'utente: finita la sfida (anche passando dai record) si torna alla scelta
                    // degli eroi, con quelli appena usati.
                    auto again = std::make_unique<cHeadToHeadMenu>(session.hero, session.rival, session.handicap);
                    if (stack.Top()) stack.Close(stack.Top()->Name());
                    session = {};
                    open.clear();
                    stack.Open(std::move(again));
                    Track(stack, open);
                } else if (!stack.Top() && !session.battle) {
                    stack.Open(std::make_unique<cMainMenu>());
                    Track(stack, open);
                } else if (const auto* level = dynamic_cast<const cLevelUpMenu*>(stack.Top());
                           level && session.reported && session.done) {
                    // [Verificato] i punti abilità si spendono con la mappa già tornata sullo sfondo.
                    const int hero = level->hero();
                    stack.Close(stack.Top()->Name());
                    resume(session.won);
                    stack.Open(std::make_unique<cLevelUpMenu>(hero));
                    Track(stack, open);
                } else if (const auto* solo_level = dynamic_cast<const cLevelUpMenu*>(stack.Top());
                           solo_level && session.reported && !session.done && session.battle) {
                    // [Verificato in gioco] anche dopo un'azione rapida dietro c'è già il menu.
                    const int hero = solo_level->hero();
                    stack.Close(stack.Top()->Name());
                    open_single();
                    stack.Open(std::make_unique<cLevelUpMenu>(hero));
                    Track(stack, open);
                } else if (!stack.Top() && session.reported) {
                    if (session.done) resume(session.won);
                    else open_single();
                }
            };
            port::Tutorial tutorial(data_folder, data->game);
            if (shot.empty()) tutorial.SetRecord(data_folder / "save/port/tutorials.txt");
            // Con --shot i suggerimenti compaiono solo col tasto di prova `tutorials`.
            bool hints = shot.empty();
            std::vector<std::string> announced;  // le schermate di cui i suggerimenti sanno
            open_tutorial = [&](const std::string& name) { return hints && tutorial.Open(name); };
            tutorial_shown = [&] { return tutorial.visible() && tutorial.modal(); };
            tutorial.SetCompleter([&](const std::string& code) { campaign.CompleteQuest(code); });
            const auto sync_tutorial = [&] {
                if (!hints || campaign.playing_scene()) return;  // sotto una scena non si vedrebbero
                const auto* details = dynamic_cast<const cHeroDetailsMenu*>(stack.Top());
                // I suggerimenti per eroe valgono per l'eroe scelto (`last_hero`, come `HeroPanel`), non per il primo.
                const auto* chosen = data->game.heroes.empty() ? nullptr : &data->game.heroes.front();
                for (const auto& hero : data->game.heroes) {
                    if (hero.name == data->game.last_hero) chosen = &hero;
                }
                tutorial.SetContext(chosen ? Utf8(chosen->name) : std::string(),
                                    details ? static_cast<int>(details->Tab()) : 0);
                for (std::size_t i = announced.size(); i-- > 0;) {
                    if (std::find(open.begin(), open.end(), announced[i]) != open.end()) continue;
                    const std::string closed = announced[i];
                    announced.erase(announced.begin() + static_cast<std::ptrdiff_t>(i));
                    tutorial.Event("OnCloseMenu", closed);
                }
                for (const std::string& name : open) {
                    if (std::find(announced.begin(), announced.end(), name) != announced.end()) continue;
                    announced.push_back(name);
                    tutorial.Event("OnOpenMenu", name);
                }
            };
            after_screens = [&] { sync_tutorial(); };
            port::SettingsOverlay overlay;
            // Il logo sta accanto all'eseguibile (copiato dalla compilazione).
            if (const char* base = SDL_GetBasePath()) {
                overlay.SetLogo(std::filesystem::path(reinterpret_cast<const char8_t*>(base)) / "logo.png");
            }
            // Aggiunta del porting: il menu di debug (F12) elenca le combinazioni di tasti per le verifiche.
            port::SettingsOverlay debug;
            if (const char* base = SDL_GetBasePath()) {
                debug.SetLogo(std::filesystem::path(reinterpret_cast<const char8_t*>(base)) / "logo.png");
            }
            debug.SetTexts("Debug", "F12 close");
            const auto menu_open = [&] { return overlay.open() || debug.open(); };
            Uint64 notice_until = 0;  // fin quando resta a schermo il nome dei fondi scelti con Ctrl+B
            const auto backdrops_name = [&] {
                static constexpr const char* kNames[] = {"Off", "Original art", "Remastered"};
                return port::Tr(wide ? kNames[dialogs] : "16:9 only");
            };
            // Ctrl+B: passa dai fondi originali ai rimasterizzati e ritorno, anche a dialogo aperto.
            const auto cycle_backdrops = [&] {
                if (overlay.open() || remaster.state() != port::Remaster::State::Idle) return;
                if (!wide) {  // in 4:3 non ha effetto: si dice solo perché
                    notice_until = SDL_GetTicks() + 2000;
                    return;
                }
                const int before = dialogs;
                dialogs = dialogs == 1 ? 2 : 1;
                if (dialogs == 2 && !remaster.Ready()) {
                    // Mancano i fondi: si preparano come dal menu F1, che ne mostra l'avanzamento.
                    if (debug.open()) debug.Toggle();
                    overlay.Toggle();
                    dialogs_before = before;
                    remaster.Start();
                    return;
                }
                save_settings();
                notice_until = SDL_GetTicks() + 2000;
            };
            debug.SetTabs({{"Debug",
                            {{"Backdrops (Ctrl+B)", backdrops_name, [&](int) { cycle_backdrops(); }}}}});
            {
                cOptionsManager& options = data->game.options;
                const auto yes_no = [&](std::string label, bool& flag, std::function<void()> apply = {}) {
                    return port::OverlayRow{std::move(label), [&flag] { return port::Tr(flag ? "Yes" : "No"); },
                                            [&flag, apply, &save_settings](int) {
                                                flag = !flag;
                                                if (apply) apply();
                                                save_settings();
                                            }};
                };
                const auto volume = [&](std::string label, int& level) {
                    return port::OverlayRow{
                        std::move(label),
                        [&level] { return level ? std::to_string(level) + " / 5" : port::Tr("Muted"); },
                        [&level, &save_settings](int step) {
                            level = std::clamp(level + step, 0, kVolumeLevels - 1);
                            save_settings();
                        }};
                };
                auto quit_asked = std::make_shared<Uint64>(0);
                std::vector<port::OverlayRow> controls{yes_no("Vibration", options.rumble)};
                for (std::size_t i = 0; i < port::kBindings.size(); ++i) {
                    controls.push_back({port::kBindings[i].label, [&bindings, i] { return bindings.Name(i); },
                                        [&overlay, &bindings, &save_settings, i](int step) {
                                            if (step != 0 || port::KeyBindings::Fixed(i)) return;
                                            overlay.Capture(port::kBindings[i].label,
                                                            [&bindings, &save_settings, i](SDL_Keycode key) {
                                                                bindings.Assign(i, key);
                                                                save_settings();
                                                            });
                                        },
                                        true});
                }
                controls.push_back({"Restore default keys", [] { return std::string(); },
                                    [&bindings, &save_settings](int step) {
                                        if (step != 0) return;
                                        bindings.Reset();
                                        save_settings();
                                    },
                                    true});
                overlay.SetTabs({
                    {"Game",
                     {{"Language",
                       [] { return std::string(port::kLanguages[port::Language()].name); },
                       [&](int step) {
                           const std::size_t count = port::kLanguages.size();
                           port::Language() = (port::Language() + count + (step < 0 ? -1 : 1)) % count;
                           language_chosen = true;
                           const TextLibrary before = data->texts;
                           data->LoadTexts(data_folder / "pak");
                           graphics.LoadLanguageFonts();
                           load_names();
                           stack.Retranslate(before);
                           if (session.battle) session.battle->Retranslate(before);
                           save_settings();
                       }},
                      yes_no("Intro movies", intro_movies),
                      {"Difficulty",  // vale dalla battaglia successiva: quella in corso ha già la sua
                       [&] { return data->game.Text("[AILEVEL" + std::to_string(data->game.difficulty) + "]"); },
                       [&](int step) {
                           data->game.difficulty = (data->game.difficulty + (step < 0 ? 2 : 1)) % 3;
                           // La tendina di «Giocatore singolo», se è aperta, segue.
                           if (auto* menu = dynamic_cast<cSinglePlayerMenu*>(stack.Find("SinglePlayerMenu"))) {
                               menu->Retext(data->texts);
                           }
                           save_settings();
                       }},
                      {"Animation speed",
                       [&speed] {
                           static constexpr const char* kNames[] = {"Normal", "Fast", "Very fast"};
                           return port::Tr(kNames[speed]);
                       },
                       [&speed, &save_settings](int step) {
                           speed = (speed + (step < 0 ? 2 : 1)) % 3;
                           save_settings();
                       }},
                      {"Move hint",
                       [&hint] {
                           static constexpr const char* kNames[] = {"No", "After 5 seconds", "After 10 seconds"};
                           return port::Tr(kNames[hint]);
                       },
                       [&hint, &save_settings](int step) {
                           hint = (hint + (step < 0 ? 2 : 1)) % 3;
                           save_settings();
                       }},
                      {"Dialogue text",
                       [&] { return port::Tr(data->game.instant_text ? "Instant" : "Letter by letter"); },
                       [&](int) {
                           data->game.instant_text = !data->game.instant_text;
                           save_settings();
                       }},
                      yes_no("Show tutorial", data->game.tutorials),
                      {"Quit game",
                       [quit_asked] {
                           return SDL_GetTicks() < *quit_asked ? port::Tr("Press again to quit") : std::string();
                       },
                       [quit_asked, &running](int step) {
                           if (step != 0) return;
                           if (SDL_GetTicks() < *quit_asked) running = false;
                           *quit_asked = SDL_GetTicks() + 3000;
                       },
                       true}}},
                    {"Video",
                     {yes_no("Full screen", fullscreen, apply_fullscreen),
                      yes_no("Vertical sync", vsync,
                             [&vsync, renderer] { SDL_SetRenderVSync(renderer, vsync ? 1 : 0); }),
                      {"Aspect ratio",
                       [&wide] { return std::string(wide ? "16:9" : "4:3"); },
                       [&wide, &save_settings, apply_wide](int) {
                           wide = !wide;
                           apply_wide();
                           save_settings();
                       },
                       true},
                      {"Rendering",
                       [&enhanced] { return port::Tr(enhanced ? "Enhanced" : "Original"); },
                       [&enhanced, &save_settings](int) {
                           enhanced = !enhanced;
                           save_settings();
                       }}}},
                    {"Sound", {volume("Music", options.music_volume), volume("Effects", options.sfx_volume)}},
                    {"Controls", std::move(controls)},
                    {"Extras",
                     {{"16:9 dialogues",
                       [&] {
                           static constexpr const char* kNames[] = {"Off", "Original art", "Remastered"};
                           const std::string name = port::Tr(kNames[dialogs]);
                           return dialogs && !wide ? name + " (" + port::Tr("16:9 only") + ")" : name;
                       },
                       [&](int step) {
                           const int before = dialogs;
                           dialogs = (dialogs + (step < 0 ? 2 : 1)) % 3;
                           // La prima volta i fondi vanno preparati: la scelta si salva solo a lavoro riuscito.
                           if (dialogs == 2 && !remaster.Ready()) {
                               dialogs_before = before;
                               remaster.Start();
                           } else {
                               save_settings();
                           }
                       }},
                      yes_no("Improved path", trail)}},
                });
                overlay.SetPopup(
                    [&]() -> std::optional<port::OverlayPopup> {
                        using State = port::Remaster::State;
                        if (remaster.state() == State::Confirm) {
                            return port::OverlayPopup{port::Tr("Download Real-ESRGAN?"),
                                                      port::Tr("45 MB from the official page github.com/xinntao"),
                                                      port::Tr("Cross: download      Esc: cancel"),
                                                      [&remaster] { remaster.Download(); }};
                        }
                        if (remaster.state() == State::Downloading || remaster.state() == State::Extracting) {
                            return port::OverlayPopup{port::Tr("Downloading Real-ESRGAN"),
                                                      std::to_string(remaster.downloaded()) + " %",
                                                      port::Tr("Esc cancels")};
                        }
                        if (remaster.state() == State::Running) {
                            return port::OverlayPopup{port::Tr("Improving backdrops"),
                                                      std::to_string(remaster.done()) + " / " +
                                                          std::to_string(remaster.total()),
                                                      port::Tr("Esc cancels")};
                        }
                        if (remaster.state() != State::Failed) return std::nullopt;
                        using Problem = port::Remaster::Problem;
                        const char* reason = remaster.problem() == Problem::Download ? "Download failed: check the connection"
                                             : remaster.problem() == Problem::Tool
                                                 ? "The upscaling tool is missing"
                                                 : "This graphics card may not be supported";
                        return port::OverlayPopup{port::Tr("Backdrops not improved"), port::Tr(reason),
                                                  port::Tr("Esc closes")};
                    },
                    [&] {
                        remaster.Cancel();
                        dialogs = dialogs_before;
                    });
            }
            // Aggiunta del porting: il posto nell'elenco è il giocatore (0 il primo pad, 1 il secondo); uno staccato lascia
            // il posto vuoto, che il prossimo collegato riprende.
            std::vector<SDL_Gamepad*> pads;
            const auto add_pad = [&pads](SDL_JoystickID id) {
                SDL_Gamepad* pad = SDL_OpenGamepad(id);
                if (!pad || std::ranges::find(pads, pad) != pads.end()) return;
                if (const auto empty = std::ranges::find(pads, nullptr); empty != pads.end()) *empty = pad;
                else pads.push_back(pad);
            };
            int input_pad = -1;          // il pad del tasto in corso; -1 la tastiera
            bool virtual_pads = false;   // prova con --keys: `p1:TASTO` e `p2:TASTO`
            bool ready[2] = {};          // sfida a due: chi ha già premuto «Inizia battaglia»
            std::string start_text[2];   // la scritta del suo pulsante, mentre mostra «Pronto!»
            // Il pad che ha aperto inventario o punti dalla scheda della sfida: finché non si chiudono risponde solo
            // lui ([Letta] 0x00120368, 0x0012f958). -1 nessuna restrizione.
            int duel_owner = -1;
            const auto two_pads = [&] {
                return virtual_pads || pads.size() - static_cast<std::size_t>(std::ranges::count(pads, nullptr)) >= 2;
            };
            // Nella sfida con due pad il tabellone risponde solo a chi è di turno; la pausa a entrambi.
            const auto allowed = [&](int pad, const std::string& key) {
                if (dynamic_cast<cHeadToHeadMenu*>(stack.Top())) duel_owner = -1;  // tornati alla scheda
                if (pad >= 0 && duel_owner >= 0 && pad != duel_owner && two_pads()) return false;
                return pad < 0 || key == "start" || !two_pads() || !session.battle || !session.battle->Duel() ||
                       !dynamic_cast<cGameMenu*>(stack.Top()) || pad == session.battle->Current();
            };
            const auto handle = [&](const std::string& key) {
                if (key == "f1") {
                    if (debug.open()) debug.Toggle();
                    overlay.Toggle();
                    return;
                }
                if (key == "f12") {
                    if (!overlay.open()) debug.Toggle();
                    return;
                }
                if (key == "backdrops") {
                    cycle_backdrops();
                    return;
                }
                if (debug.open()) {
                    debug.Key(key);
                    return;
                }
                if (overlay.open()) {
                    overlay.Key(key);
                    return;
                }
                if (dynamic_cast<cSplashMenu*>(stack.Top())) {
                    if (key == "a") {
                        audio.Play("snd_buttdown");
                        stack.Run([](cSageMenu& menu) { menu.OnCommand(666); });  // il pad invisibile della schermata
                    }
                    return;
                }
                if (key.empty() || !allowed(input_pad, key)) return;
                hint_idle = 0;
                if (typing) {
                    edit_key(key);
                    return;
                }
                sync_tutorial();
                if (tutorial.visible()) {
                    // Il ✕ che chiude un riquadro bloccante non arriva alla schermata sotto.
                    const bool modal = tutorial.modal();
                    if (key == "a" && modal) audio.Play("snd_buttdown");
                    if (key == "a") tutorial.Click();
                    if (modal || tutorial.modal() || (key == "a" && tutorial.visible())) return;
                }
                // [Letta] cOppTuteMenu::vf23: il fumetto di una mossa suggerita si chiude usando il tabellone.
                if (key == "a" && session.battle && dynamic_cast<cGameMenu*>(stack.Top())) bubble.reset();
                // «Altre info» (cerchio). Nelle abilità il riquadro segue la scelta ([Verificato in gioco]); altrove
                // qualsiasi tasto lo chiude.
                const bool abilities = stack.Top() && (dynamic_cast<cBuyStatsMenu*>(stack.Top()) ||
                                                       dynamic_cast<cLevelUpMenu*>(stack.Top()));
                // [Verificato in gioco] nella bottega il riquadro resta, segue la scelta e gli altri tasti agiscono.
                const bool shop = stack.Top() && dynamic_cast<cShopMenu*>(stack.Top());
                if (info && shop && key == "y") {
                    info = false;
                    return;
                }
                if (shop && key == "b") info = false;  // uscendo dalla bottega
                if (info && !shop && !(abilities && (key == "up" || key == "down")) &&
                    !(stack.Top() && stack.Top()->Name() == "YesNoMenu")) {
                    info = false;
                    return;
                }
                if (key == "y" && stack.Top() &&
                    (abilities || dynamic_cast<cShopMenu*>(stack.Top()) ||
                     dynamic_cast<cHeroDetailsMenu*>(stack.Top()) || dynamic_cast<cSelectMenu*>(stack.Top()))) {
                    info = true;
                    return;
                }
                // Sfida a due. Con due pad ognuno cambia il proprio eroe (L1/R1 o croce) e la battaglia parte quando hanno
                // premuto ✕ entrambi ([Letto] 0x0011dc88). Con un pad solo o la tastiera ([Ipotesi] del porting): L1/R1 il
                // primo eroe, sinistra e destra il secondo, ✕ avvia.
                if (auto* head = dynamic_cast<cHeadToHeadMenu*>(stack.Top()); head && drop.widget.empty()) {
                    const bool split = two_pads() && input_pad >= 0;
                    if (split && input_pad > 1) return;
                    // Con un pad solo o la tastiera inventario e punti sono del primo eroe.
                    if (key == "x" || key == "y") {
                        const int player = split ? input_pad : 0;
                        bool opened = false;
                        stack.Run([&](cSageMenu&) {
                            opened = key == "x" ? head->OpenInventory(player) : head->OpenLevelUp(player);
                        });
                        if (opened) {
                            duel_owner = split ? input_pad : -1;
                            audio.Play("snd_buttdown");
                        }
                        Track(stack, open);
                        serve();
                        return;
                    }
                    const bool sideways = key == "left" || key == "right";
                    if (sideways || key == "left_bumper" || key == "right_bumper") {
                        const int player = split ? input_pad : sideways ? 1 : 0;
                        const int before = head->Hero(player);
                        head->NextHero(player, key == "left" || key == "left_bumper" ? -1 : 1);
                        if (head->Hero(player) != before) {
                            ready[player] = false;
                            audio.Play("snd_buttup");
                        }
                        return;
                    }
                    if (key == "a" || key == "b") {
                        audio.Play("snd_buttdown");
                        if (key == "a" && split) {
                            ready[input_pad] = !ready[input_pad];
                            if (!ready[0] || !ready[1]) return;
                        }
                        ready[0] = ready[1] = false;
                        stack.Run([&key](cSageMenu& menu) { menu.OnCommand(key == "a" ? 0 : 999); });
                        Track(stack, open);
                        serve();
                        return;
                    }
                }
                // La tendina aperta prende i tasti.
                if (!drop.widget.empty()) {
                    const Widget* widget = stack.Top() ? stack.Top()->Layout().Find(drop.widget) : nullptr;
                    const int count = widget ? static_cast<int>(widget->items.size()) : 0;
                    if (key == "up" && count) drop.chosen = (drop.chosen + count - 1) % count;
                    if (key == "down" && count) drop.chosen = (drop.chosen + 1) % count;
                    if (key == "a") {
                        audio.Play("snd_buttdown");
                        stack.Select(drop.widget, drop.chosen);
                    }
                    if (key == "a" || key == "b") drop = {};
                    Track(stack, open);
                    serve();
                    return;
                }
                if (key == "a" && stack.Top()) {
                    const Widget* widget = stack.Top()->Layout().Find(stack.Top()->Focus());
                    if (widget && widget->enabled && !widget->items.empty() &&
                        (widget->kind == WidgetKind::Droplist || widget->kind == WidgetKind::GamepadDroplist)) {
                        drop = {widget->name, std::max(widget->selection, 0)};
                        audio.Play("snd_buttdown");
                        return;
                    }
                }
                // Le tendine da pad hanno un tasto proprio (i grilletti).
                if (cSageMenu* top = stack.Top()) {
                    for (const Widget& widget : top->Layout().Widgets()) {
                        if (widget.kind != WidgetKind::GamepadDroplist || !widget.visible || !widget.enabled ||
                            widget.items.empty() || widget.Attribute("gp_button") != key) {
                            continue;
                        }
                        drop = {widget.name, std::max(widget.selection, 0)};
                        audio.Play("snd_buttdown");
                        return;
                    }
                }
                if (auto* game = dynamic_cast<cGameMenu*>(stack.Top())) {
                    // Durante le animazioni si può solo mettere in pausa.
                    // Run rimanda la liberazione dei menu chiusi: la mossa può finire la battaglia e chiudere `game`.
                    stack.Run([&](cSageMenu&) {
                        const bool aiming = game->mode() == cGameMenu::Mode::Target;
                        std::string pressed_key = key;
                        // Porting: il secondo giocatore della sfida ha i suoi incantesimi a destra, quindi L1 (sinistra)
                        // mostra quelli dell'avversario e R1 i suoi.
                        if (session.battle->Duel() && session.battle->Current() == 1) {
                            if (key == "left_bumper") pressed_key = "right_bumper";
                            else if (key == "right_bumper") pressed_key = "left_bumper";
                        }
                        if (!session.battle->Busy() || key == "start") PressInBattle(*game, pressed_key);
                        // [Letto] 0x00113a28: l'incantesimo chiede di scegliere un bersaglio.
                        if (!aiming && game->mode() == cGameMenu::Mode::Target) audio.Play("snd_extrainput");
                    });
                } else if (dynamic_cast<cPuzzleMenu*>(stack.Top()) && key == "start") {
                    stack.Open(std::make_unique<cPauseMenu>());  // [Verificato in gioco]
                } else if (auto* game_of = dynamic_cast<cPuzzleMenu*>(stack.Top())) {
                    stack.Run([&](cSageMenu&) {
                        if (key == "up") game_of->Move(0, -1);
                        else if (key == "down") game_of->Move(0, 1);
                        else if (key == "left") game_of->Move(-1, 0);
                        else if (key == "right") game_of->Move(1, 0);
                        else if (key == "a" || (key == "b" && game_of->selected())) game_of->Confirm();
                    });
                } else if (!session.battle && campaign.Key(key)) {
                } else if ((key == "up" || key == "down") && stack.Top() &&
                           port::MoveInList(*stack.Top(), key == "up" ? -1 : 1)) {
                    audio.Play("snd_buttup");
                } else {
                    // [Letto] vf23/vf24: scorrendo queste liste suona il rilascio di un pulsante.
                    const std::string top_name = stack.Top() ? stack.Top()->Name() : std::string();
                    if ((key == "up" || key == "down") &&
                        (top_name == "LevelUpMenu" || top_name == "BuyStatsMenu" || top_name == "TavernMenu" ||
                         top_name == "GetQuestMenu" || top_name == "HeroDetailsMenu")) {
                        audio.Play("snd_buttup");
                    }
                    Press(stack, key);
                }
                Track(stack, open);
                serve();
            };
            // Fa avanzare la battaglia: passi da mostrare, mossa del mostro, schermata di fine.
            double release = 0;  // il rilascio del pulsante suona un attimo dopo la pressione
            // Opacità dei due riquadri della mappa in 16:9 (sinistro, destro).
            std::array<float, 2> box_fade{1, 1};
            const auto update = [&](double seconds) {
                if (!shot.empty()) hear(seconds);
                for (const std::string& tag : stack.TakeSounds()) {
                    if (tag == "snd_buttup") release = 0.1;
                    else audio.Play(tag);
                }
                if (release > 0 && (release -= seconds) <= 0) audio.Play("snd_buttup");
                monster_shown = stack.Top() && stack.Top()->Name() == "MonsterInfoMenu" ? monster_shown + seconds : 0;
                if (!session.battle) bubble.reset();
                if (auto* city = dynamic_cast<cCityMenu*>(stack.Find("CityMenu"))) {
                    if (built && (built->second += static_cast<float>(seconds)) >= BuildEffect::kSeconds) built.reset();
                    if (const auto building = city->TakeBuilt()) built.emplace(*building, 0.0f);
                } else {
                    built.reset();
                }
                data->save_icon = std::max(0.0, data->save_icon - seconds);
                if (session.battle && dynamic_cast<cGameMenu*>(stack.Top())) {
                    const std::vector<std::string> calls = session.battle->TakeTutorialCalls();
                    // Prima le schermate già aperte: un loro evento chiuderebbe il suggerimento della lezione.
                    if (!calls.empty() && after_screens) after_screens();
                    for (const std::string& call : calls) {
                        if (call.starts_with("TUTORIAL_OPEN ")) open_tutorial(call.substr(14));
                        else if (auto parsed = ParseBubble(call, data->game)) bubble = std::move(parsed);
                    }
                }
                // Anche qui: scie ed effetti partono prima del disegno (con `--shot` non si disegna a ogni passo).
                if (session.battle) session.battle->SetWide(wide);
                if (puzzle) puzzle->SetWide(wide);
                if (!session.battle) {
                    // I giochi senza avversario: animazioni, poi l'eventuale chiusura.
                    if (puzzle) {
                        if (auto* solo = dynamic_cast<cPuzzleMenu*>(stack.Top())) {
                            puzzle->Update(seconds * kSpeeds[speed], *solo);
                            stack.Run([solo](cSageMenu&) { solo->Tick(); });
                        }
                    }
                    if (pending_retry) std::exchange(pending_retry, {})();
                    campaign.SetWide(wide);  // anche qui: con `--shot` non si disegna a ogni passo
                    campaign.Update(seconds);
                    for (const bool right : {false, true}) {
                        // Il riquadro sotto cui stanno il cursore o l'eroe lascia vedere la mappa, in un quarto di secondo.
                        const SDL_FRect box = right ? SDL_FRect{856, 13, 498, 154} : SDL_FRect{14, 13, 402, 154};
                        const float goal = campaign.MapUnder(box, right) ? 0.35f : 1;
                        const float step = static_cast<float>(seconds) * 0.65f / 0.25f;
                        box_fade[right] += std::clamp(goal - box_fade[right], -step, step);
                    }
                    Track(stack, open);
                    serve();
                    return;
                }
                auto* game = dynamic_cast<cGameMenu*>(stack.Top());
                if (!game && !session.menu_done) return;  // pausa
                session.battle->Update(seconds * kSpeeds[speed]);
                // Non nella sfida a due, né sopra i suggerimenti della lezione.
                const bool waiting = hint != 0 && game && !bubble && !session.battle->Duel() && !session.battle->Over() &&
                                     !session.battle->Busy() && !session.battle->Starting() &&
                                     session.battle->Current() == 0;
                hint_idle = waiting ? hint_idle + seconds : 0;
                session.battle->SetHint(waiting && hint_idle >= kHintAfter[hint]);
                if (game) game->SetStarting(session.battle->Starting());
                if (game && session.battle->CountDown(seconds)) {
                    stack.Run([game](cSageMenu&) { game->Button(cGameMenu::Pad::Cancel); });
                }
                if (game && session.battle->turn_seconds() > 0) {
                    // [Verificato in gioco] lo scudo sta dalla parte di chi muove, sempre con due cifre.
                    const bool counting = !session.battle->Over(), rival = session.battle->Current() == 1;
                    char left[8];
                    std::snprintf(left, sizeof left, "%02d", static_cast<int>(std::ceil(session.battle->time_left())));
                    for (const bool right : {false, true}) {
                        const bool shown = counting && right == rival;
                        if (Widget* text = game->Layout().Find(right ? "str_rtime" : "str_ltime")) {
                            text->visible = shown;
                            text->text = left;
                        }
                        if (Widget* back = game->Layout().Find(right ? "icon_rtimebg" : "icon_ltimebg")) {
                            back->visible = shown;
                        }
                    }
                }
                if (session.battle->Busy()) {
                    session.pause = 0.6;
                    return;
                }
                if (game && !session.battle->Over() && !session.battle->Duel() && session.battle->Current() == 1) {
                    session.pause -= seconds * kSpeeds[speed];
                    if (session.pause <= 0 && game->PrepareEnemy()) {
                        session.pause = 1.0;  // [Letto] 0x001aa1d8: l'anello rosso resta un secondo
                    } else if (session.pause <= 0) {
                        game->PlayEnemy();
                        Track(stack, open);
                    }
                } else if (session.battle->Over() && !session.reported) {
                    session.reported = true;
                    if (game) stack.Close("GameMenu");
                    // [Letta] 0x00159ca0 e 0x0015b3e8: il punteggio si calcola sempre; in classifica vanno solo le
                    // sfide a due e le battaglie del giocatore singolo (non missioni, catture, addestramento).
                    HiScoreEntry score = session.battle->ScoreEntry(data->game.difficulty);
                    const bool ranked = session.battle->Duel() || !session.done;
                    const auto add_score = [&](BattleSummary& result) {
                        result.score = score.score;
                        result.ranked = ranked;
                        if (!ranked) return;
                        const std::time_t now = std::time(nullptr);
                        char date[16] = {};
                        std::strftime(date, sizeof date, "%m-%d-%y", std::localtime(&now));
                        score.date.assign(date, date + std::strlen(date));
                        result.new_record = data->records[0].Add(score);
                    };
                    if (session.battle->Duel()) {
                        // La sfida non cambia gli eroi.
                        audio.RequestMusic(MusicState::Victory);  // [Letto] cVictoryMenu::vf19
                        audio.Play("snd_victory");
                        BattleSummary result = session.battle->DuelSummary();
                        add_score(result);
                        data->Save();
                        stack.Open(std::make_unique<cVictoryMenu>(session.hero, result));
                        Track(stack, open);
                        serve();
                        return;
                    }
                    SaveHero& hero = data->game.heroes[static_cast<std::size_t>(session.hero)];
                    const auto profession = data->game.professions.find(hero.profession);
                    BattleSummary summary = session.battle->Apply(
                        hero, profession == data->game.professions.end() ? nullptr : &profession->second);
                    add_score(summary);
                    data->Save();
                    const bool won = summary.outcome == BattleSummary::Outcome::Victory;
                    session.won = won;
                    audio.RequestMusic(won ? MusicState::Victory : MusicState::Defeat);
                    audio.Play(won ? "snd_victory" : "snd_defeat");
                    audio.Play(won ? "snd_voice_victory" : "snd_voice_defeat");
                    stack.Open(std::make_unique<cVictoryMenu>(session.hero, summary));
                    Track(stack, open);
                }
                serve();
            };
            const auto draw = [&] {
                graphics.BeginFrame(SDL_GetTicks());
                SDL_SetRenderTarget(renderer, page);
                SDL_SetRenderDrawColor(renderer, 0, 0, 0, 255);
                SDL_RenderClear(renderer);
                // [Ipotesi] sotto le schermate il fondo comune (cStartupBackdropMenu, senza file).
                campaign.SetWide(wide);
                campaign.SetGlowPath(trail);
                const bool map_wide = wide && !session.battle && campaign.active() && !campaign.playing_scene() &&
                                      MapInSight(stack, open);
                const bool minigame = !session.battle && std::any_of(open.begin(), open.end(), [&](const std::string& name) {
                    return dynamic_cast<const cPuzzleMenu*>(stack.Find(name)) != nullptr;
                });
                // Le schermate con un fondo intero largo 4:3 (vittoria, scheda del mostro) vanno fra due bande nere.
                const bool backdrop = std::any_of(open.begin(), open.end(), [&](const std::string& name) {
                    cSageMenu* menu = stack.Find(name);
                    if (!menu) return false;
                    const auto& widgets = menu->Layout().Widgets();
                    return std::any_of(widgets.begin(), widgets.end(), [](const Widget& widget) {
                        return widget.graphic == "img_backdrop_fading";
                    });
                });
                // Il dialogo in 16:9 copre tutto, qualunque schermata abbia sotto.
                const bool talking = wide && dialogs > 0 && !session.battle && campaign.active() &&
                                     dynamic_cast<cConversationMenu*>(stack.Top());
                campaign.SetWideDialogs(talking, wide && dialogs == 2 ? &remaster : nullptr);
                remaster.Poll();
                const float shift =
                    talking || (wide && !backdrop && (session.battle || map_wide || minigame)) ? port::wide::kShift : 0;
                page_width = kWidth + static_cast<int>(shift);
                scale = 1;
                int out_width = 0, out_height = 0;
                if (enhanced && SDL_GetRenderOutputSize(renderer, &out_width, &out_height) && out_width > 0 && out_height > 0) {
                    scale = std::min(static_cast<float>(out_width) / static_cast<float>(page_width),
                                     static_cast<float>(out_height) / kHeight);
                }
                // La pagina segue la finestra (ridimensionata, a schermo intero).
                const int need_width = static_cast<int>(std::ceil(port::wide::kWidth * scale));
                const int need_height = static_cast<int>(std::ceil(kHeight * scale));
                float have_width = 0, have_height = 0;
                SDL_GetTextureSize(page, &have_width, &have_height);
                if (static_cast<int>(have_width) != need_width || static_cast<int>(have_height) != need_height) {
                    if (SDL_Texture* resized = SDL_CreateTexture(renderer, SDL_PIXELFORMAT_RGBA32,
                                                                 SDL_TEXTUREACCESS_TARGET, need_width, need_height)) {
                        SDL_DestroyTexture(page);
                        page = resized;
                        SDL_SetRenderTarget(renderer, page);
                        SDL_RenderClear(renderer);
                    } else {
                        scale = 1;  // troppo grande per la scheda video: si resta sulla pagina che c'è
                    }
                }
                SDL_SetRenderScale(renderer, scale, scale);
                if (session.battle) {
                    session.battle->SetWide(shift > 0);
                    session.battle->Draw(graphics, dynamic_cast<const cGameMenu*>(stack.Top()));
                } else if (campaign.active() && stack.Find("MapMenu")) {
                    campaign.DrawMap(graphics);
                } else if (minigame && puzzle) {
                    // [Verificato in gioco] forgia: fondo con un ritratto; [Ipotesi] lo stesso per lo studio, e quello
                    // con due ritratti (Skin_Backdrop_Capture) per la cattura.
                    puzzle->SetWide(shift > 0);
                    puzzle->DrawBackdrop(graphics);
                } else {
                    graphics.Draw(DrawImage{"img_backdrop", 0, 0, kWidth, kHeight});
                }
                // La scheda resta sotto inventario e punti: eroi e «Pronto!» valgono anche allora.
                auto* duel_menu = dynamic_cast<cHeadToHeadMenu*>(stack.Find("HeadToHeadMenu"));
                duel_shown = duel_menu;
                if (auto* head = duel_menu) {
                    for (int player = 0; player < 2; ++player) head->SetReady(player, ready[player]);
                    for (int player = 0; player < 2; ++player) {
                        Widget* button = head->Layout().Find(player == 0 ? "str_startbutt1" : "str_startbutt2");
                        if (!button) continue;
                        if (ready[player] && button->text != port::Tr("Ready")) {
                            start_text[player] = std::exchange(button->text, port::Tr("Ready"));
                        } else if (!ready[player] && button->text == port::Tr("Ready")) {
                            button->text = start_text[player];
                        }
                    }
                } else {
                    ready[0] = ready[1] = false;
                }
                if (auto* head = dynamic_cast<cHeadToHeadMenu*>(stack.Top()); head) {
                    // Il secondo giocatore è già dentro (anche senza eroi, dove resta solo l'avviso): via l'invito a premere ✕.
                    for (const char* widget : {"str_plr2login0", "str_plr2login1", "str_plr2login2", "icon_plr2login",
                                               "icon_plr2bg"}) {
                        if (Widget* found = head->Layout().Find(widget)) found->visible = false;
                    }
                }
                // Il riquadro della bottega sta sopra di lei, anche sotto la domanda di conferma.
                Render(stack, open, graphics, drawing, data_folder / "pak/Assets", data->game.heroes, drop.widget,
                       [&](cSageMenu& menu) {
                           if (info && dynamic_cast<cShopMenu*>(&menu)) port::DrawInfo(graphics, menu, data->game);
                       }, shift / 2,
                       &box_fade);
                // Le fasce dei minigiochi passano sopra ritratti e regole.
                graphics.SetTransform();
                if (puzzle && dynamic_cast<cPuzzleMenu*>(stack.Top())) puzzle->DrawBanners(graphics);
                if (session.battle && dynamic_cast<cGameMenu*>(stack.Top())) session.battle->DrawBanners(graphics);
                graphics.SetTransform(1, shift / 2);
                if (info && stack.Top() && !dynamic_cast<cShopMenu*>(stack.Top())) {
                    port::DrawInfo(graphics, *stack.Top(), data->game);
                }
                sync_tutorial();
                if (!session.battle && campaign.active()) {
                    graphics.SetTransform(1, map_wide && !talking ? 0 : shift / 2);  // sulla mappa sono già punti dello schermo
                    campaign.DrawOverlay(graphics);
                    graphics.SetTransform(1, shift / 2);
                }
                if (!drop.widget.empty() && stack.Top()) {
                    if (const Widget* widget = stack.Top()->Layout().Find(drop.widget)) {
                        port::DrawDropList(graphics, stack.Top()->Layout(), *widget, drop.chosen);
                    }
                }
                if (session.battle && dynamic_cast<cGameMenu*>(stack.Top())) {
                    // [Letta] 0x001c32b0 (TUTORIAL_GLOW_WIDGET): il riquadro della vita del nemico, allargato di 60 e
                    // 30, lampeggia finché c'è la prima spiegazione.
                    if (tutorial.current() == "Quest_T1") {
                        const float beat = 0.5f + 0.5f * std::sin(static_cast<float>(SDL_GetTicks()) / 200.0f);
                        graphics.SetTransform(1, shift);
                        graphics.Sheet("Assets/Graphics/InteractiveTutorial.png", {0, 437, 300, 75}, {667, 18, 364, 82},
                                       false, beat);
                    }
                    if (bubble) {
                        // Il fumetto si sposta quanto il punto che indica.
                        const float x = bubble->target.x + bubble->target.w / 2, y = bubble->target.y + bubble->target.h;
                        const SDL_FPoint at = shift > 0 ? port::wide::Place(x, y) : SDL_FPoint{x, y};
                        graphics.SetTransform(1, at.x - x, at.y - y);
                        DrawBubble(graphics, *bubble);
                    }
                }
                graphics.SetTransform(1, shift / 2);
                tutorial.Draw(graphics);
                // Aggiunta del porting: due anelli che girano nell'angolo in basso a destra dicono che si è appena
                // salvato (versione, misura e posizione scelte dall'utente).
                graphics.SetTransform(1, shift);
                if (data->save_icon > 0) graphics.SaveIcon({kWidth - 68, kHeight - 68, 56, 56});
                graphics.SetTransform(1, shift / 2);
                if (SDL_GetTicks() < notice_until && !menu_open()) {
                    graphics.Text("font_system_yellow", backdrops_name(), 16, 8);
                }
                overlay.Draw(graphics);
                debug.Draw(graphics);
                graphics.SetTransform();
            };
            stack.Open(std::make_unique<cMainMenu>());
            Track(stack, open);
            if (!shot.empty()) {
                std::istringstream list(keys);
                // Dopo ogni tasto si aspettano le animazioni e il turno del mostro; `wait` lascia passare un secondo,
                // `auto` muove l'eroe con la mossa suggerita (`auto*N` per N volte).
                // Nei minigiochi si porta il cursore sulla mossa suggerita e la si esegue.
                const auto solve = [&] {
                    int x1, y1, x2, y2;
                    auto* solo = dynamic_cast<cPuzzleMenu*>(stack.Top());
                    if (!solo || !puzzle || !puzzle->Suggest(x1, y1, x2, y2)) return;
                    stack.Run([&](cSageMenu&) {
                        if (solo->selected()) solo->Confirm();
                        solo->Move(x1 - solo->x(), y1 - solo->y());
                        solo->Confirm();
                        solo->Move(x2 - x1, y2 - y1);
                    });
                    Track(stack, open);
                    serve();
                };
                const auto settle = [&] {
                    for (int i = 0; i < 2000 && puzzle && puzzle->Busy() &&
                                    dynamic_cast<cPuzzleMenu*>(stack.Top()); ++i) {
                        update(0.02);
                    }
                    for (int i = 0; i < 200 && !session.battle && campaign.active(); ++i) update(0.02);
                    for (int i = 0; i < 20000 && session.battle; ++i) {
                        const bool idle = !session.battle->Busy() &&
                                          (session.battle->Over() ? session.reported
                                           : session.battle->Duel() || session.battle->Current() == 0);
                        if (idle) break;
                        update(0.02);
                    }
                };
                const auto run_key = [&](const std::string& key) {
                    if (key == "wait") {
                        for (int i = 0; i < 50; ++i) update(0.02);
                        return;
                    }
                    if (key.rfind("tap:", 0) == 0) {
                        // `tap:TASTO:N`: il tasto, poi solo N cinquantesimi (per fotografare un'animazione a metà).
                        const std::size_t colon = key.find(':', 4);
                        handle(key.substr(4, colon - 4));
                        if (colon == std::string::npos) return;
                        for (int i = std::atoi(key.c_str() + colon + 1); i > 0; --i) update(0.02);
                        return;
                    }
                    if (key.rfind("move:", 0) == 0) {
                        // La mossa suggerita, fotografata dopo N cinquantesimi senza aspettare la fine.
                        if (auto* game = dynamic_cast<cGameMenu*>(stack.Top())) game->PlayHero();
                        solve();
                        for (int i = std::atoi(key.c_str() + 5); i > 0; --i) update(0.02);
                        return;
                    }
                    if (key.rfind("auto", 0) == 0) {
                        const int times = key.size() > 5 ? std::atoi(key.c_str() + 5) : 1;
                        for (int i = 0; i < times; ++i) {
                            if (auto* game = dynamic_cast<cGameMenu*>(stack.Top())) game->PlayHero();
                            solve();
                            settle();
                        }
                        return;
                    }
                    if (key == "tutorials") {
                        hints = true;
                        return;
                    }
                    if (key.rfind("tap:", 0) == 0) {  // il tasto senza aspettare: per fotografare il cammino
                        handle(key.substr(4));
                        for (int i = 0; i < 25; ++i) update(0.02);
                        return;
                    }
                    if (key.rfind("steer:", 0) == 0) {
                        // `steer:X:Y:S`: la spinta (X, Y) tenuta per S secondi, poi rilasciata.
                        float x = 0, y = 0, seconds = 0;
                        if (std::sscanf(key.c_str() + 6, "%f:%f:%f", &x, &y, &seconds) == 3) {
                            campaign.Steer(x, y);
                            for (int i = static_cast<int>(seconds / 0.02f); i > 0; --i) update(0.02);
                            campaign.Steer(0, 0);
                        }
                        return;
                    }
                    if (key == "remaster") {  // aspetta la fine della rimasterizzazione
                        using State = port::Remaster::State;
                        while (remaster.state() == State::Downloading || remaster.state() == State::Extracting ||
                               remaster.state() == State::Running) {
                            SDL_Delay(50);
                            remaster.Poll();
                        }
                        return;
                    }
                    if (key.rfind("goto:", 0) == 0) {
                        campaign.Teleport(key.substr(5));
                        return;
                    }
                    if (key.rfind("spawn:", 0) == 0) {  // senza aspettare: l'effetto va fotografato subito
                        campaign.ToggleEncounter(key.substr(6));
                        for (int i = 0; i < 20; ++i) update(0.02);
                        return;
                    }
                    if (key.rfind("gold:", 0) == 0) {
                        // L'oro dell'eroe corrente; va dato prima di aprire la schermata che lo mostra.
                        for (SaveHero& hero : data->game.heroes) {
                            if (hero.name == data->game.last_hero) hero.gold = std::atoi(key.c_str() + 5);
                        }
                        return;
                    }
                    if (key.rfind("xp:", 0) == 0) {
                        campaign.SetExperience(std::atoi(key.c_str() + 3));
                        return;
                    }
                    if (key.rfind("intro:", 0) == 0) {  // l'incontro fotografato a metà dello stemma
                        if (campaign.active()) campaign.Meet(key.substr(6), true);
                        for (int i = 0; i < 80; ++i) update(0.02);
                        return;
                    }
                    if (key.rfind("meet:", 0) == 0) {
                        if (campaign.active()) campaign.Meet(key.substr(5), true);
                        settle();
                        return;
                    }
                    if (key == "splash") {  // la schermata del titolo, dopo i filmati
                        open_splash();
                        return;
                    }
                    if (key.rfind("scene:", 0) == 0) {
                        campaign.PlayScene("Assets/CutScenes/" + key.substr(6) + ".xml");
                        return;
                    }
                    if (key.rfind("capture:", 0) == 0) {  // la prova di cattura, senza la battaglia che la precede
                        capture_game(0, key.substr(8), [](bool) {});
                        settle();
                        return;
                    }
                    if (key == "bolt") {
                        if (session.battle) {
                            session.battle->ShowLightning(116, 131, 790, 131);
                            session.battle->ShowLightning(487, 221, 487, 571);
                            for (int i = 0; i < 8; ++i) update(0.02);
                        }
                        return;
                    }
                    if (key.rfind("fx:", 0) == 0) {
                        // L'effetto parte sul tabellone e sul ritratto nemico; la foto arriva dopo tre decimi.
                        if (session.battle) {
                            session.battle->ShowEffect(key.substr(3), 512, 396);
                            session.battle->ShowEffect(key.substr(3), 790, 131);
                            for (int i = 0; i < 15; ++i) update(0.02);
                        }
                        return;
                    }
                    if (key.rfind("p1:", 0) == 0 || key.rfind("p2:", 0) == 0) {  // il tasto da un pad
                        virtual_pads = true;
                        input_pad = key[1] - '1';
                        handle(key.substr(3));
                        input_pad = -1;
                        settle();
                        return;
                    }
                    handle(key);
                    settle();
                };
                const auto snapshot = [&](int wait_ms) {
                // Due fotogrammi, per vedere le dissolvenze concluse.
                draw();
                SDL_Delay(wait_ms);
                draw();
                const SDL_Rect used{0, 0, static_cast<int>(page_width * scale), static_cast<int>(kHeight * scale)};
                SDL_SetRenderScale(renderer, 1, 1);  // la lettura è in punti della pagina
                SDL_Surface* pixels = SDL_RenderReadPixels(renderer, &used);
                if (!pixels || !SDL_SavePNG(pixels, shot.c_str())) {
                    SDL_Log("immagine non salvata: %s", SDL_GetError());
                    result = 1;
                }
                SDL_DestroySurface(pixels);
                };
                if (keys != "-") {
                    for (std::string key; std::getline(list, key, ',');) run_key(key);
                    snapshot(1600);
                } else {
                    // Per giocare da riga di comando: ogni riga è una lista di tasti; dopo ciascuna si salva la
                    // schermata e si scrive quale menu è in cima. `quit` chiude.
                    for (std::string line; std::getline(std::cin, line) && line != "quit";) {
                        std::istringstream keys_of(line);
                        for (std::string key; std::getline(keys_of, key, ',');) run_key(key);
                        snapshot(300);
                        const cSageMenu* top = stack.Top();
                        std::printf("top=%s focus=%s battle=%d\n", top ? top->Name().c_str() : "-",
                                    top ? top->Focus().c_str() : "-", session.battle ? 1 : 0);
                        std::fflush(stdout);
                    }
                }
                running = false;
            }
            // All'avvio i filmati, poi il titolo; con --shot solo su richiesta (chiave `splash`).
            port::Movies movies;
            if (shot.empty()) {
                open_splash();
                if (intro_movies) movies.Start(data_folder);
            }
            Uint64 last = SDL_GetTicksNS();
            // [Letto] 0x001ea280: una direzione tenuta (croce o leva) si ripete ogni 300 ms.
            constexpr Uint64 kRepeat = 300;
            static const char* const kDirections[4] = {"up", "down", "left", "right"};
            Uint64 repeat_at[4] = {};
            bool was_held[4] = {};
            std::vector<std::array<bool, 2>> trigger_held;  // L2 e R2 di ogni pad, al giro precedente
            const auto pressed = [&](const std::string& key) {
                for (int d = 0; d < 4; ++d) {
                    if (key != kDirections[d]) continue;
                    was_held[d] = true;
                    repeat_at[d] = SDL_GetTicks() + kRepeat;
                }
                handle(key);
            };
            // Aggiunta del porting: Alt+Invio passa dalla finestra allo schermo intero (quello del desktop, con le fasce
            // nere) e ritorno. Il tasto non arriva al gioco.
            const auto switched = [&](const SDL_Event& event) {
                if (event.type != SDL_EVENT_KEY_DOWN || !(event.key.mod & SDL_KMOD_ALT) ||
                    (event.key.key != SDLK_RETURN && event.key.key != SDLK_KP_ENTER)) {
                    return false;
                }
                if (!event.key.repeat) {
                    fullscreen = !fullscreen;
                    apply_fullscreen();
                    save_settings();
                }
                return true;
            };
            // I pad già collegati alla finestra del primo avvio non si annunciano di nuovo.
            if (int count = 0; SDL_JoystickID* ids = SDL_GetGamepads(&count)) {
                for (int i = 0; i < count; ++i) add_pad(ids[i]);
                SDL_free(ids);
            }
            while (running) {
                if (movies.active()) {
                    for (SDL_Event event; SDL_PollEvent(&event);) {
                        if (switched(event)) continue;
                        if (event.type == SDL_EVENT_QUIT) running = false;
                        if (event.type == SDL_EVENT_GAMEPAD_ADDED) add_pad(event.gdevice.which);
                        if ((event.type == SDL_EVENT_KEY_DOWN && !event.key.repeat) ||
                            event.type == SDL_EVENT_GAMEPAD_BUTTON_DOWN) {
                            movies.Skip();
                        }
                    }
                    SDL_SetRenderTarget(renderer, nullptr);
                    SDL_SetRenderDrawColor(renderer, 0, 0, 0, 255);
                    SDL_RenderClear(renderer);
                    movies.Draw(renderer, kWidth, kHeight);
                    SDL_RenderPresent(renderer);
                    SDL_Delay(5);
                    last = SDL_GetTicksNS();
                    continue;
                }
                const SDL_FPoint push = HeldDirection(pads, bindings);
                // Col menu F1 aperto il gioco sta fermo (la musica continua).
                campaign.Steer(menu_open() ? 0 : push.x, menu_open() ? 0 : push.y);
                const Uint64 now = SDL_GetTicksNS();
                const double elapsed = static_cast<double>(now - last) / 1e9;
                double step = elapsed;
                // Lo schermo mostra i fotogrammi a ritmo costante, ma il ciclo si risveglia con un po' di anticipo o di
                // ritardo: con la sincronia verticale il tempo di gioco va a periodi interi dello schermo, o la mappa
                // scorre a scatti.
                const SDL_DisplayMode* mode =
                    vsync ? SDL_GetCurrentDisplayMode(SDL_GetDisplayForWindow(window)) : nullptr;
                if (mode && mode->refresh_rate > 0) {
                    const double period = 1.0 / mode->refresh_rate, frames = std::round(elapsed / period);
                    if (frames >= 1 && std::abs(elapsed - frames * period) < 0.3 * period) step = frames * period;
                }
                if (!menu_open()) update(std::min(step, 0.05));
                hear(elapsed);
                last = now;
                for (SDL_Event event; SDL_PollEvent(&event);) {
                    if (switched(event)) continue;
                    if (event.type == SDL_EVENT_QUIT) running = false;
                    if (event.type == SDL_EVENT_KEY_DOWN && event.key.key == SDLK_F1) {
                        if (!event.key.repeat) handle("f1");
                        continue;
                    }
                    if (event.type == SDL_EVENT_KEY_DOWN && !overlay.capturing() &&
                        (event.key.key == SDLK_F12 || (event.key.key == SDLK_B && (event.key.mod & SDL_KMOD_CTRL)))) {
                        if (!event.key.repeat) handle(event.key.key == SDLK_F12 ? "f12" : "backdrops");
                        continue;
                    }
                    // Il menu F1 sta assegnando un tasto: è questo.
                    if (event.type == SDL_EVENT_KEY_DOWN && overlay.capturing()) {
                        if (event.key.key == SDLK_ESCAPE) {
                            if (!event.key.repeat) handle("f1");  // annulla l'attesa
                        } else if (!event.key.repeat && !port::KeyBindings::Reserved(event.key.key)) {
                            overlay.Captured(event.key.key);
                            // Ancora premuto: non deve valere subito come direzione.
                            for (int d = 0; d < 4; ++d) was_held[d] = true, repeat_at[d] = SDL_GetTicks() + kRepeat;
                        }
                        continue;
                    }
                    if (typing && !menu_open() && (event.type == SDL_EVENT_TEXT_INPUT || event.type == SDL_EVENT_KEY_DOWN)) {
                        if (event.type == SDL_EVENT_TEXT_INPUT) {
                            // Solo Latin-1, come i caratteri del gioco.
                            const char* text = event.text.text;
                            for (Uint32 code = SDL_StepUTF8(&text, nullptr); code; code = SDL_StepUTF8(&text, nullptr)) {
                                if (code >= 256) continue;
                                edit_name([code](cCreateHeroMenu& create) { create.Type(static_cast<char16_t>(code)); });
                            }
                        } else if (event.key.key == SDLK_BACKSPACE) {
                            edit_name([](cCreateHeroMenu& create) { create.Erase(); });
                        } else if (event.key.key == SDLK_UP) {
                            edit_key("up");
                        } else if (event.key.key == SDLK_DOWN) {
                            edit_key("down");
                        } else if (event.key.key == SDLK_RETURN || event.key.key == SDLK_ESCAPE) {
                            edit_key(event.key.key == SDLK_RETURN ? "a" : "b");
                        }
                        continue;
                    }
                    if (event.type == SDL_EVENT_KEY_DOWN) {
                        std::string key = bindings.Action(event.key.key);
                        // Le rune si scelgono solo col quadrato, dove la croce non fa nulla: lì vale anche il tasto della croce.
                        if (event.key.key == bindings.Key(4) && !menu_open() &&
                            dynamic_cast<cSelectRuneMenu*>(stack.Top())) {
                            key = "x";
                        }
                        // Le direzioni le ripete il programma, col passo del gioco.
                        const bool direction = key == "up" || key == "down" || key == "left" || key == "right";
                        if (!direction || !event.key.repeat) pressed(key);
                    }
                    if (event.type == SDL_EVENT_GAMEPAD_ADDED) add_pad(event.gdevice.which);
                    if (event.type == SDL_EVENT_GAMEPAD_REMOVED) {
                        if (SDL_Gamepad* gone = SDL_GetGamepadFromID(event.gdevice.which)) {
                            std::ranges::replace(pads, gone, static_cast<SDL_Gamepad*>(nullptr));
                            SDL_CloseGamepad(gone);
                            ready[0] = ready[1] = false;
                        }
                    }
                    if (event.type == SDL_EVENT_GAMEPAD_BUTTON_DOWN) {
                        const auto found = std::ranges::find(pads, SDL_GetGamepadFromID(event.gbutton.which));
                        input_pad = found == pads.end() ? -1 : static_cast<int>(found - pads.begin());
                        pressed(ButtonName(static_cast<SDL_GamepadButton>(event.gbutton.button)));
                        input_pad = -1;
                    }
                }
                // I grilletti sono assi: valgono come un tasto quando passano un quarto della corsa.
                trigger_held.resize(pads.size());
                for (std::size_t slot = 0; slot < pads.size(); ++slot) {
                    for (int side = 0; side < 2; ++side) {
                        const bool down = pads[slot] && SDL_GetGamepadAxis(pads[slot], side ? SDL_GAMEPAD_AXIS_RIGHT_TRIGGER
                                                                                            : SDL_GAMEPAD_AXIS_LEFT_TRIGGER) > 8192;
                        if (down && !trigger_held[slot][static_cast<std::size_t>(side)]) {
                            input_pad = static_cast<int>(slot);
                            pressed(side ? "right_trigger" : "left_trigger");
                            input_pad = -1;
                        }
                        trigger_held[slot][static_cast<std::size_t>(side)] = down;
                    }
                }
                const bool* keys = SDL_GetKeyboardState(nullptr);
                for (int d = 0; d < 4; ++d) {
                    static const SDL_Scancode kArrows[4] = {SDL_SCANCODE_UP, SDL_SCANCODE_DOWN, SDL_SCANCODE_LEFT,
                                                            SDL_SCANCODE_RIGHT};
                    static const SDL_GamepadButton kCross[4] = {SDL_GAMEPAD_BUTTON_DPAD_UP, SDL_GAMEPAD_BUTTON_DPAD_DOWN,
                                                                SDL_GAMEPAD_BUTTON_DPAD_LEFT,
                                                                SDL_GAMEPAD_BUTTON_DPAD_RIGHT};
                    bool held = (!typing || menu_open()) && (keys[kArrows[d]] || bindings.Held(static_cast<std::size_t>(d), keys));
                    int holder = -1;
                    for (std::size_t slot = 0; slot < pads.size(); ++slot) {
                        SDL_Gamepad* pad = pads[slot];
                        if (!pad || !allowed(static_cast<int>(slot), kDirections[d])) continue;
                        // La leva vale oltre un quarto della corsa, come nel gioco.
                        const int axis = SDL_GetGamepadAxis(pad, d < 2 ? SDL_GAMEPAD_AXIS_LEFTY : SDL_GAMEPAD_AXIS_LEFTX);
                        if (!held && (SDL_GetGamepadButton(pad, kCross[d]) || (d % 2 ? axis : -axis) > 8192)) {
                            held = true;
                            holder = static_cast<int>(slot);
                        }
                    }
                    if (held && (!was_held[d] || SDL_GetTicks() >= repeat_at[d])) {
                        input_pad = holder;
                        pressed(kDirections[d]);
                        input_pad = -1;
                    }
                    was_held[d] = held;
                }
                // L'eroe cambia con L1 e R1 senza chiedere di salvare le impostazioni: lo si scrive qui.
                if (written_hero != data->game.last_hero) {
                    written_hero = data->game.last_hero;
                    save_settings();
                }
                draw();
                SDL_SetRenderTarget(renderer, nullptr);
                SDL_SetRenderDrawColor(renderer, 0, 0, 0, 255);
                SDL_RenderClear(renderer);
                SDL_SetRenderLogicalPresentation(renderer, page_width, kHeight, SDL_LOGICAL_PRESENTATION_LETTERBOX);
                const SDL_FRect used{0, 0, static_cast<float>(page_width) * scale, kHeight * scale};
                SDL_RenderTexture(renderer, page, &used, nullptr);
                SDL_RenderPresent(renderer);
                if (!vsync) SDL_Delay(4);  // senza sincronia il ciclo non deve girare a vuoto
            }
        }
    }
    SDL_DestroyTexture(page);
    SDL_DestroyRenderer(renderer);
    SDL_DestroyWindow(window);
    SDL_Quit();
    return result;
}
