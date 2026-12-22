// Native program, stage 1 (docs/public/TECHNICAL_NOTES.md): 1024x768 window, menu stack, pad and keyboard.
//
// Usage: wargstone [--data FOLDER] [--save FILE] [--saves FOLDER] [--keys KEYS|-] [--shot FILE.png] The program saves
// in its own files in the user's folder (PcSave), or in that of --saves. FILE of --save: the `BESLES-54995` file
// extracted from the memory card (tools/ps2_memcard.py), from which to import the first time; it is only read.
// KEYS: comma-separated list of up, down, left, right, a, b, x, y, start, back, left_bumper... With --shot the window
// stays hidden: the keys are executed, the image is saved and the program exits; `--icons keys` puts the keyboard
// symbols in it (the pad's otherwise).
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
#include "KeyCap.hpp"
#include "Log.hpp"
#include "Pointer.hpp"
#include "Prepare.hpp"
#include "UserFolder.hpp"
#include "Credits.hpp"
#include "EdgeGlow.hpp"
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

// The game data the screens read; the tables not loaded yet stay empty.
// The award of every `Awards/*.lua`: OnAddAward calls QUEST_ADD_SKILL(skill, points). The number is the constant
// (32-bit float, type 3) that in the compiled block follows the skill name.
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
            const std::string name(kSkills[skill], std::string(kSkills[skill]).size() + 1);  // with the final zero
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
    mutable std::optional<port::PcSave> store;  // empty = nothing is written
    mutable double save_icon = 0;               // seconds for which the save symbol stays
    mutable std::future<void> writing;          // after `store`: on closing, wait before destroying it

    // Writing goes all the way to disk and takes several milliseconds: it goes on another thread, with a copy of the
    // data, or the journey on the map stutters at every stop. One at a time, in the order in which they are requested.
    void Save() const {
        if (!store) return;
        if (writing.valid()) writing.get();
        writing = std::async(std::launch::async, [this, heroes = game.heroes, table = records[0].Save()] {
            std::string error;
            if (!store->Write(heroes, table, error)) SDL_Log("save not written: %s", error.c_str());
        });
        save_icon = 3;
    }

    // The texts of the chosen language, also in place of another: those of quests and dialogues already read are
    // reread.
    void LoadTexts(const std::filesystem::path& pak) {
        const std::vector<std::string> read = texts.Files();
        texts = TextLibrary{};
        const std::filesystem::path language = pak / port::LanguageFolder();
        std::error_code error;
        // The PS2's own texts (PlatformText) are in `ps2/`.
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
        // [Verified in game] a forged item is called "<base and modifier> <power>" ("Kriss of Avarice"), is described
        // with the effect of the base followed by that of the power, goes in the slot of the base and sells at a
        // quarter of kRunicCost. They enter the item table, which thus treats them like the others.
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
        // [Planned] the game's name generator (`.nam` files).
        return texts.size() > 0 && !game.professions.empty();
    }

    // [Hypothesis] the game keeps the tables in file name order.
    static std::vector<std::filesystem::path> Files(const std::filesystem::path& folder) {
        std::error_code error;
        std::vector<std::filesystem::path> files;
        for (const auto& entry : std::filesystem::directory_iterator(folder, error)) {
            if (entry.path().extension() == ".xml") files.push_back(entry.path());
        }
        std::sort(files.begin(), files.end());
        return files;
    }

    // The heroes of the PC save; the first time, those of the memory card file `card`.
    void LoadHeroes(const std::filesystem::path& card) {
        if (store) {
            port::PcSave::Content content = store->Load();
            for (const std::string& problem : content.problems) SDL_Log("save: %s", problem.c_str());
            game.heroes = std::move(content.heroes);
            records[0].Load(content.records);
        }
        if ((!store || !store->HasData()) && ImportCard(card)) Save();
        // "Last Hero" then comes from the port's settings; [Planned] those of the game's save.
        if (!game.heroes.empty()) game.last_hero = game.heroes.front().name;
    }

    // Adds the heroes and records of the memory card file, which stays as it is. False if it is not readable.
    bool ImportCard(const std::filesystem::path& card) {
        const auto found = ReadSaveRecords(card.string());
        if (!found) {
            SDL_Log("no save in %s", card.string().c_str());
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
                SDL_Log("a hero on the memory card is unreadable: not imported");
                continue;
            }
            const bool present = std::any_of(game.heroes.begin(), game.heroes.end(),
                                             [&](const SaveHero& other) { return other.name == hero->name; });
            if (!present) game.heroes.push_back(std::move(*hero));
        }
        return true;
    }
};

// The battle in progress, if any.
struct Session {
    std::unique_ptr<port::Battle> battle;
    int hero = 0, rival = 0;  // rival: the second hero in the two-player duel
    bool handicap = false;    // two-player duel
    bool menu_done = false;  // cGameMenu closed with the battle over
    bool reported = false;   // the end screen has been opened
    double pause = 0;        // wait before the monster's move
    std::function<void(bool)> done;  // campaign battle: what to do afterwards
    bool won = false;
};

// The balloon of the moves suggested by the lessons (cOppTuteMenu, 0x0013b2d0): box and text.
struct Bubble {
    SDL_FRect source, target, body;  // `body`: where the text is
    std::string sheet, text;
};

// "TUTORIAL_OPPTUTE_SWAP x1,y1,x2,y2,text,0,1" and similar. [Read] 0x001c4ef8, 0x001c4c80, 0x001c49c0 the starting
// points (the cell is the centre, from 312+25 and 196+25 in steps of 50); [Verified in game] on the horizontal swap the
// balloon's position relative to the gems; the others follow from the offsets read.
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
    for (int i = 0; i < 2; ++i) {  // the two flags at the end
        if (const std::size_t comma = rest.rfind(','); comma != std::string::npos) rest.erase(comma);
    }
    const auto centre_x = [](int x) { return 337.0f + 50.0f * static_cast<float>(x - 1); };
    const auto centre_y = [](int y) { return 221.0f + 50.0f * static_cast<float>(y - 1); };
    Bubble bubble;
    bubble.sheet = "Assets/Graphics/ps2/OppTuteDialog_50.png";
    bubble.text = game.Text(rest);
    float left = 0, top = 0;
    if (name == "TUTORIAL_OPPTUTE_SWAP" && value[0] == value[2]) {  // vertical swap: arrows on the right
        const float x = centre_x(value[0]) - 50, y = centre_y(std::min(value[1], value[3])) - 25;
        left = x - 269, top = y - 35;
        bubble.source = {0, 256, 224, 176};
        bubble.body = {left + 10, top + 7, 248, 168};
    } else {
        float x = 100, y = 350 + 50.0f * static_cast<float>(value[0]);  // spell: the place in the list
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
    // The balloon is made 20% more transparent at the user's request (2026-12-16); the text stays solid.
    graphics.Sheet(bubble.sheet, bubble.source, bubble.target, false, 0.8f);
    const int width = static_cast<int>(bubble.body.w) - 20;
    const int height = static_cast<int>(graphics.Wrap("font_speech", bubble.text, width).size()) *
                       graphics.LineHeight("font_speech");
    graphics.Draw(DrawText{"font_speech", bubble.text, static_cast<int>(bubble.body.x + bubble.body.w / 2) - width / 2,
                           static_cast<int>(bubble.body.y + (bubble.body.h - static_cast<float>(height)) / 2), width,
                           height + 10, kTextCenter});
}

// In battle the d-pad and buttons go to cGameMenu (0x00112970), not to the widget focus.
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

// The pad button, as it is called in the menu files (`gp_button`). [Verified] from the Skin_Gamepad icons: on PS2 `a`
// is cross, `b` triangle, `x` square, `y` circle.
void Press(cMenuStack& stack, const std::string& key) {
    if (key == "up" || key == "down" || key == "left" || key == "right") {
        stack.Move(key);
    } else if (!stack.Button(key) && key == "a" && !dynamic_cast<cSelectRuneMenu*>(stack.Top())) {
        // [Verified in game by the user] the runes are chosen only with square: cross does not press the rows.
        stack.Activate();
    }
}

// [Read] 0x00134050: the analogue stick (in thousandths) in push units; the d-pad is worth six. The vibration ([Read]
// 0x0022d988: strength from 0 to 1 and milliseconds) that accompanies the board sounds: gems landing (0x001a73b0),
// rewards of a line (0x001acd38) and mana drain (0x001a9e78).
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

// The push held now on keyboard and pad.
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

// `analysis/` in the current folder or, going up, above that of the executable (start with double click or from the
// IDE).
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

// Draws the screens from the first opened to the last; the focused widget is highlighted.
// Where a piece of GameMenu goes in 16:9, from its 4:3 corner.
void PlaceInBattle(int& x, int& y) {
    if (y == 654) {  // str_turn, under the title of the fight
        x += static_cast<int>(port::wide::kCentre), y = 709;
    } else if (y == 686) {  // L1 and R1
        x = x < 512 ? 316 : 1013, y = 688;
    } else if (y >= 72 && y <= 90 && x >= 303 && x < 721) {  // the turn time, under the marker
        x += x < 512 ? -17 : 354, y += 213;
    } else {
        const SDL_FPoint at = port::wide::Place(static_cast<float>(x), static_cast<float>(y));
        x = static_cast<int>(at.x), y = static_cast<int>(at.y);
    }
}

// Where a piece of MapMenu goes in 16:9: the two top boxes go towards the corners (the title bar is not there).
void PlaceOnMap(int& x, int& y) {
    if (y >= 300) return;
    x += x >= 470 ? static_cast<int>(port::wide::kShift) + 32 : -28;
    y -= 30;
}

// True if above the map there are at most small windows: the full screens stay 4:3.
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

// Where a piece of the minigames goes in 16:9: the columns at the edges, title above the grid and objective below.
void PlaceOnPuzzle(DrawCommand& command, bool capture) {
    int& x = command.is_text ? command.text.x : command.image.x;
    int& y = command.is_text ? command.text.y : command.image.y;
    if (command.is_text && (y == 614 || y == 642)) {  // str_help, wider
        x = 333, y = 682, command.text.width = 700;
    } else if (command.is_text && x == 256) {  // str_capture, the title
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
        drawing = menu;  // for the graphics that read its data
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
            graphics.SetBitmap("bmp_listportraits", std::string(portrait.begin(), portrait.end()));  // ASCII path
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
        // The inventory rows are written by the list (port/Lists): the boxes keep the little square.
        if (dynamic_cast<const cHeroDetailsMenu*>(menu)) {
            for (int i = 0; i < cHeroDetailsMenu::kRows; ++i) {
                if (Widget* box = menu->Layout().Find("chk_" + std::to_string(i))) {
                    box->text.clear();
                    box->state = WidgetState::Normal;  // the chosen row is marked by the bar, not by the box
                }
            }
        }
        if (dynamic_cast<const cShopMenu*>(menu)) {
            for (int i = 0; i < cShopMenu::kRows; ++i) {  // [Verified in game] as above
                Widget* button = menu->Layout().Find("butt_buy" + std::to_string(i));
                if (button && button->enabled) button->state = WidgetState::Normal;
            }
        }
        if (dynamic_cast<const cBuyStatsMenu*>(menu)) {
            for (int i = 0; i < 7; ++i) {  // [Verified in game] as above
                Widget* button = menu->Layout().Find("butt_skill" + std::to_string(i));
                if (button && button->enabled) button->state = WidgetState::Normal;
            }
        }
        // The bright bar follows the chosen skill; in the file it starts 4 points above the first button in the Temple
        // and at the same height in the level up ([Hypothesis] for the latter).
        const bool temple = dynamic_cast<const cBuyStatsMenu*>(menu) != nullptr;
        if ((temple || dynamic_cast<const cLevelUpMenu*>(menu)) && menu->Focus().rfind("butt_skill", 0) == 0) {
            const Widget* button = menu->Layout().Find(menu->Focus());
            Widget* glow = menu->Layout().Find("icon_selglow");
            if (button && glow) glow->y = button->y - (temple ? 4 : 0);
        }
        // The open drop-down leaves its button in the normal state ([Verified in game]).
        if (!open_list.empty()) {
            if (Widget* list = menu->Layout().Find(open_list)) list->state = WidgetState::Normal;
        }
        const auto draw_cursor = [&](const cCreateHeroMenu& create) {
            const Widget* field = menu->Layout().Find("edit_name");
            if (!field || !create.editing()) return;
            // [Verified in game] the box under the current letter, as wide as it (at least 8).
            const std::string& text = field->text;
            std::size_t last = text.size() - 1;
            while (last > 0 && (static_cast<unsigned char>(text[last]) & 0xc0) == 0x80) --last;  // UTF-8
            const std::string before = text.substr(0, last), letter = text.substr(last);
            const int shift = 2 * std::atoi(field->Attribute("buttonx").c_str()) +
                              std::atoi(field->Attribute("buttonwidth").c_str());
            const int x = menu->Layout().X() + field->x + shift + std::atoi(field->Attribute("textx").c_str()) +
                          graphics.Advance(field->font, before);
            // Port, at the user's request: a light box that blinks, in place of the dark `img_editor_blink`. It is
            // drawn under the letter, so it is fainter when there is one.
            if (SDL_GetTicks() / 500 % 2 == 0) {
                graphics.Fill({static_cast<float>(x), static_cast<float>(menu->Layout().Y() + field->y + 5),
                               static_cast<float>(std::max(graphics.Width(field->font, letter), 8)), 40},
                              {245, 235, 210, static_cast<Uint8>(letter == " " ? 255 : 110)});
            }
        };
        // In 16:9 the screens stay centred; the pieces of GameMenu follow the battle.
        const auto* minigame = dynamic_cast<const cPuzzleMenu*>(menu);
        const bool board = shift > 0 && (minigame || dynamic_cast<const cGameMenu*>(menu));
        const bool on_map = shift > 0 && menu->Name() == "MapMenu";
        graphics.SetTransform(1, board || on_map ? 0 : shift);
        // Port, the user's design for 16:9: on the monster screen the map stays behind, and in place of the monster
        // twice the hero comes from the left and the monster from the right, over the parchment and under its words.
        const bool encounter = shift > 0 && dynamic_cast<const cMonsterInfoMenu*>(menu);
        // In the same way the victory or defeat sheet leaves the battle behind, under its mist.
        const bool over_battle = shift > 0 && dynamic_cast<const cVictoryMenu*>(menu);
        // Port: the credits' black background and title bar leave a few rows uncovered at the top and bottom.
        if (dynamic_cast<const cCreditsMenu*>(menu)) graphics.Fill({0, 0, 1024, 768}, {0, 0, 0, 255});
        for (DrawCommand command : menu->Layout().Draw()) {
            if (over_battle && !command.is_text && command.image.tag == "img_backdrop_fading") continue;
            if (encounter && !command.is_text) {
                const std::string& tag = command.image.tag;
                // The background, the two monsters of the original and the framed portrait, now redundant.
                if (tag == "img_backdrop_fading" || tag == "img_mimpics" || tag == "img_charportrait" ||
                    tag == "img_characterbg" || tag.starts_with("img_frm_")) {
                    continue;
                }
            }
            if (on_map) {
                // The box under which the cursor or the hero are lets the map show through.
                const int cx = command.is_text ? command.text.x : command.image.x;
                const int cy = command.is_text ? command.text.y : command.image.y;
                const bool boxed = cy < 300 && (command.is_text || command.image.height < 600);
                const bool right = cx >= 470;
                if (cy >= 660 && cx < 300) continue;  // "START Menu": removed at the user's request
                graphics.SetFade(boxed && box_fade ? (*box_fade)[right] : 1);
                if (command.is_text) {
                    PlaceOnMap(command.text.x, command.text.y);
                } else if (command.image.tag == "img_border_top_xbox") {
                    continue;
                } else if (command.image.height < 600) {  // not the map levels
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
                // The name cursor is below the letters.
                if (const auto* create = dynamic_cast<const cCreateHeroMenu*>(menu)) {
                    const Widget* field = menu->Layout().Find("edit_name");
                    if (field && command.text.text == field->text) draw_cursor(*create);
                }
                graphics.Draw(command.text);
            } else {
                graphics.Draw(command.image);
                if (encounter && command.image.tag == "img_bigscroll") {
                    // The whole 16:9 page, in the coordinates of the centred screen.
                    const int side = static_cast<int>(shift);
                    graphics.Draw(DrawImage{"img_encounter", -side, 0, kWidth + 2 * side, kHeight});
                }
            }
        }
        graphics.SetFade();
        graphics.SetTransform(1, on_map ? 0 : shift);
        port::DrawScrollbar(graphics, *menu);
        if (above) above(*menu);
        graphics.SetTransform();
    }
}

// The opening order: the stack does not expose it, it is kept here.
void Track(cMenuStack& stack, std::vector<std::string>& open) {
    std::erase_if(open, [&stack](const std::string& name) { return !stack.Find(name); });
    // Also those opened by another one while it was opening, which were never on top.
    for (const std::string& name : stack.Names()) {
        if (std::find(open.begin(), open.end(), name) != open.end()) continue;
        open.push_back(name);
        SDL_LogDebug(SDL_LOG_CATEGORY_APPLICATION, "screen %s", name.c_str());
    }
}

}  // namespace

int main(int argc, char** argv) try {
    std::filesystem::path data_folder, save_file, saves_folder, install_image;
    std::string keys, shot, icons;
    std::filesystem::path log_folder;
    bool prepare = false;  // RecompLauncher's setup step: no window
    for (int i = 1; i < argc; ++i) {
        const std::string option = argv[i];
        if (option == "--prepare") {
            prepare = true;
            continue;
        }
        if (option.starts_with("--game=")) {  // one argument, so that the launcher can leave it out
            install_image = std::filesystem::path(reinterpret_cast<const char8_t*>(argv[i] + 7));
            continue;
        }
        if (i + 1 >= argc) break;
        if (option == "--data") data_folder = argv[i + 1];
        if (option == "--save") save_file = argv[i + 1];
        if (option == "--saves") saves_folder = argv[i + 1];
        if (option == "--install") install_image = argv[i + 1];  // tests: the first run with this file
        if (option == "--keys") keys = argv[i + 1];
        if (option == "--shot") shot = argv[i + 1];
        if (option == "--icons") icons = argv[i + 1];  // tests: `keys` shows the keyboard symbols in a --shot
        if (option == "--log") log_folder = argv[i + 1];  // tests: the log also with --shot
        ++i;
    }
    // Next to the saves: %APPDATA%/Wargstone/Wargstone on Windows.
    if (log_folder.empty() && shot.empty()) log_folder = port::UserFolder();
    static const port::LogFile log(log_folder);  // static: still open in the handlers at the end of main
    const int sdl = SDL_GetVersion();
    SDL_Log("Wargstone %s, %s, SDL %d.%d.%d", WARGSTONE_VERSION, SDL_GetPlatform(), SDL_VERSIONNUM_MAJOR(sdl),
            SDL_VERSIONNUM_MINOR(sdl), SDL_VERSIONNUM_MICRO(sdl));
    const bool data_given = !data_folder.empty();
    // Under the launcher the data are in its folder, never in an `analysis/` found by chance.
    if (!data_given && !port::FromLauncher()) data_folder = FindData();
    if (prepare) {
        port::Language() = port::SystemLanguage();
        const std::filesystem::path user = port::UserFolder();
        if (user.empty()) return 1;
        if (!data_given) data_folder = user / "data";
        const char* base_path = SDL_GetBasePath();
        const std::filesystem::path base(reinterpret_cast<const char8_t*>(base_path ? base_path : ""));
        port::Remaster remaster;
        remaster.Setup({base / "upscaler", data_folder / "upscaler", user / "upscaler"},
                       data_folder / "png/Assets/Conversations", data_folder / "png/Assets/CutScenes",
                       user / "remaster/Conversations");
        return port::Prepare({install_image, data_folder, &remaster});
    }
    // The click that activates the window also counts: after a file is dropped on it from the Explorer, or a dialog
    // is closed, the first click would otherwise be lost and the "Play" button needed two.
    SDL_SetHint(SDL_HINT_MOUSE_FOCUS_CLICKTHROUGH, "1");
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
    SDL_Log("renderer: %s", SDL_GetRendererName(renderer));
    SDL_SetRenderVSync(renderer, 1);
    SDL_SetRenderLogicalPresentation(renderer, kWidth, kHeight, SDL_LOGICAL_PRESENTATION_LETTERBOX);
    SDL_Texture* page =
        SDL_CreateTexture(renderer, SDL_PIXELFORMAT_RGBA32, SDL_TEXTUREACCESS_TARGET,
                          static_cast<int>(port::wide::kWidth), kHeight);  // as wide as 16:9

    int result = 0;
    {
        // The system language, until one is chosen from the F1 menu.
        port::Language() = port::SystemLanguage();
        bool language_chosen = false;
        // First run: without `analysis/` and without `--data` the data installed next to the saves apply; if they are
        // not there yet, the window prepares them from the player's disc. It never installs over a folder that already
        // has some.
        std::error_code missing;
        // The folder the heroes are saved in, also known to the first-run window.
        std::filesystem::path own = saves_folder;
        if (own.empty() && shot.empty()) {
            if (const std::filesystem::path user = port::UserFolder(); !user.empty()) own = user / "saves";
        }
        const bool own_data = data_folder.empty() || (data_given && !std::filesystem::exists(data_folder / "pak", missing));
        if (own_data && !data_given) {
            data_folder = own.empty() ? std::filesystem::path("data") : own.parent_path() / "data";
        }
        const char* base_path = SDL_GetBasePath();
        const std::filesystem::path base(reinterpret_cast<const char8_t*>(base_path ? base_path : ""));
        // Port: the enlarged pictures are next to the saves, generated from those of the disc.
        port::Remaster remaster;
        remaster.Setup({base / "upscaler", data_folder / "upscaler",
                        own.empty() ? std::filesystem::path() : own.parent_path() / "upscaler"},
                       data_folder / "png/Assets/Conversations", data_folder / "png/Assets/CutScenes",
                       own.empty() ? std::filesystem::path() : own.parent_path() / "remaster/Conversations");
        const bool installing = own_data && !port::HasGameData(data_folder);
        // The first-run window installs the data and then makes the pictures; with the data already there it comes
        // back for the pictures alone. A failure may be a mere interruption (the program that makes them was
        // stopped), so it gives up only after three of them. Tests (`--shot`) see it only with `--install`.
        const std::filesystem::path failed =
            own.empty() ? std::filesystem::path() : own.parent_path() / "remaster/failed";
        int failures = 0;
        std::ifstream failed_log(failed);
        for (std::string line; std::getline(failed_log, line);) ++failures;
        failed_log.close();
        const bool enlarge = remaster.Available() && (shot.empty() || !install_image.empty()) &&
                             // The launcher's setup step has already tried: no second window when it is done.
                             !(port::FromLauncher() && port::Prepared(data_folder)) && failures < 3 &&
                             (installing || !remaster.Ready());
        if (installing || enlarge) {
            port::SetupOptions setup{data_folder, base / "logo.png", install_image, shot};
            setup.remaster = enlarge ? &remaster : nullptr;
            setup.failed = failed;
            setup.installed = !installing;
            if (!installing) setup.image.clear();
            if (!port::RunSetup(window, renderer, setup)) {
                SDL_Quit();
                return 0;
            }
            if (!shot.empty()) {  // the test ends with the installation screen
                SDL_Quit();
                return 0;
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
        const std::u8string data_name = data_folder.u8string();
        SDL_Log("data: %s", reinterpret_cast<const char*>(data_name.c_str()));
        port::Graphics graphics(renderer, data_folder);
        auto data = std::make_unique<Data>();
        if (!page || !graphics.Load() || !data->Load(data_folder / "pak")) {
            SDL_Log("game data not found or not readable");
            SDL_ShowSimpleMessageBox(SDL_MESSAGEBOX_ERROR, "Wargstone",
                                     port::Tr("Game data not found: use --data with the folder holding pak/ and png/.").c_str(),
                                     nullptr);
            result = 1;
        } else {
            // With --shot reading and writing happen only in the --saves folder.
            if (saves_folder.empty() && shot.empty()) {
                if (const std::filesystem::path user = port::UserFolder(); !user.empty()) {
                    saves_folder = user / "saves";
                } else {
                    SDL_Log("save folder: %s", SDL_GetError());
                }
            }
            if (!saves_folder.empty()) data->store.emplace(saves_folder);
            // To import: the copy written so far by the program, if there is one, otherwise the one extracted from the
            // memory card.
            if (save_file.empty()) {
                const std::filesystem::path own = data_folder / "save/port/BESLES-54995";
                save_file = std::filesystem::exists(own) ? own : data_folder / "save/user/BESLES-54995/BESLES-54995";
            }
            // The settings are in a file of ours next to the save (the game keeps them on the memory card).
            const std::filesystem::path settings = data_folder / "save/port/settings.txt";
            std::string stored_hero;  // the last hero used, in UTF-8, on its line
            // The port's options (F1 menu), in the same file.
            bool fullscreen = false, vsync = true, intro_movies = true;
            bool recomp_settings_asked = false;  // "Recomp Settings" of the main menu: opens the F1 menu
            bool forced_full = false;  // full screen only because of Big Picture mode: not written to the settings
            const char* mode = SDL_getenv("RECOMPLAUNCHER_MODE");
            const bool big_picture = mode && std::string_view(mode) == "bigpicture";
            bool wide = shot.empty();  // starts in 16:9; the test screens stay 4:3, like the original
            // "Mods": in 16:9, the rebuilt screens or, like the PS2, the 4:3 picture stretched over them.
            bool rebuilt_mode = true;
            const auto rebuilt = [&] { return wide && rebuilt_mode; };    // the port's 16:9 screens
            const auto stretched = [&] { return wide && !rebuilt_mode; };
            // Speed of the animations on the board (battles and minigames): the turn timer does not change.
            static constexpr double kSpeeds[] = {1, 1.5, 2};
            int speed = 0;
            // Improved rendering: the page is drawn at the window's resolution instead of 1024x768.
            bool enhanced = true;
            float scale = 1;  // page points per game point
            // "Mods" tab: 16:9 dialogues off, with the disc backgrounds or with the enlarged ones.
            int dialogs = 2;  // remastered; without the pictures the original art shows
            int dialogs_before = 0;  // the choice to go back to if the remastering fails
            bool trail = shot.empty();  // "Mods": path as a trail of lights; on, except in tests
            // "Mods": a button in the main menu that quits the game; on, except in tests.
            const bool quit_button = shot.empty();  // always on, except in tests
            // Level of the voices, apart from the effects; without a choice, that of the effects.
            int voices = -1;
            // Move hint: off, or after so many seconds without buttons in your own turn.
            static constexpr double kHintAfter[] = {0, 5, 10, 20, 30};
            int hint = 0;
            double hint_idle = 0;
            port::KeyBindings bindings;
            port::InputDevice device;
            // The test screens show the pad's symbols, like the original, unless `--icons keys`.
            device.set_keyboard(shot.empty() || icons == "keys");
            if (shot.empty()) {
                std::ifstream in(settings);
                cOptionsManager& options = data->game.options;
                for (std::string key; in >> key;) {
                    if (key == "language") {  // already read above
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
                    if (key == "voices") voices = std::clamp(value, 0, 5);
                    if (key == "tutorials") data->game.tutorials = value != 0;
                    if (key == "rumble") options.rumble = value != 0;
                    if (key == "difficulty") data->game.difficulty = std::clamp(value, 0, 2);
                    if (key == "timelimit") data->game.time_limit = std::clamp(value, 0, 4);
                    if (key == "duellimit") data->game.duel_time_limit = std::clamp(value, 0, 7);
                    if (key == "fullscreen") fullscreen = value != 0;
                    if (key == "vsync") vsync = value != 0;
                    if (key == "movies") intro_movies = value != 0;
                    if (key == "wide") wide = value != 0;
                    if (key == "widemode") rebuilt_mode = value != 0;
                    if (key == "enhanced") enhanced = value != 0;
                    if (key == "dialogs") dialogs = std::clamp(value, 0, 2);
                    if (key == "trail") trail = value != 0;
                    if (key == "speed") speed = std::clamp(value, 0, 2);
                    if (key == "hint") hint = std::clamp(value, 0, 4);
                    if (key == "instanttext") data->game.instant_text = value != 0;
                    for (std::size_t i = 0; i < port::kBindings.size(); ++i) {
                        if (key == port::kBindings[i].setting) bindings.Assign(i, static_cast<SDL_Keycode>(value));
                    }
                }
            }
            if (voices < 0) voices = data->game.options.sfx_volume;
            const auto save_settings = [&] {
                if (!shot.empty()) return;
                std::error_code error;
                std::filesystem::create_directories(settings.parent_path(), error);
                std::ofstream out(settings);
                const cOptionsManager& options = data->game.options;
                out << "music " << options.music_volume << "\nsfx " << options.sfx_volume << "\nvoices " << voices << "\ntutorials "
                    << data->game.tutorials << "\nrumble " << options.rumble << "\n"
                    << "difficulty " << data->game.difficulty << "\ntimelimit " << data->game.time_limit
                    << "\nduellimit " << data->game.duel_time_limit << "\n"
                    << "fullscreen " << (fullscreen && !forced_full) << "\nvsync " << vsync << "\nmovies " << intro_movies << "\nwide "
                    << wide << "\nwidemode " << rebuilt_mode << "\ndialogs " << dialogs << "\ntrail " << trail  << "\nenhanced " << enhanced << "\nspeed " << speed << "\nhint " << hint << "\ninstanttext "
                    << data->game.instant_text << "\n";
                for (std::size_t i = 0; i < port::kBindings.size(); ++i) {
                    out << port::kBindings[i].setting << ' ' << bindings.Key(i) << '\n';
                }
                if (language_chosen) out << "language " << port::LanguageFolder() << "\n";
                if (!data->game.last_hero.empty()) out << "hero " << Utf8(data->game.last_hero) << "\n";
            };
            const auto apply_fullscreen = [&] {
                forced_full = false;  // the player has chosen
                if (!SDL_SetWindowFullscreen(window, fullscreen)) SDL_Log("full screen: %s", SDL_GetError());
            };
            // The window takes the shape of the chosen format; the 4:3 screens sit at its centre.
            const auto apply_wide = [&] {
                if (!shot.empty() || fullscreen || (SDL_GetWindowFlags(window) & SDL_WINDOW_MAXIMIZED)) return;
                SDL_SetWindowSize(window, wide ? static_cast<int>(port::wide::kWidth) : kWidth, kHeight);
            };
            if (wide) {
                apply_wide();
                if (shot.empty()) SDL_SetWindowPosition(window, SDL_WINDOWPOS_CENTERED, SDL_WINDOWPOS_CENTERED);
            }
            if (fullscreen) apply_fullscreen();
            if (big_picture && !fullscreen && shot.empty()) {
                // Launched from Big Picture mode of RecompLauncher: full screen, without changing the saved choice.
                fullscreen = forced_full = true;
                apply_fullscreen();
                forced_full = true;
            }
            int page_width = kWidth;  // the part of the page used by the last frame
            SDL_SetRenderVSync(renderer, vsync ? 1 : 0);
            data->LoadHeroes(save_file);
            for (const SaveHero& hero : data->game.heroes) {  // if it is gone, the first one stays
                if (Utf8(hero.name) == stored_hero) data->game.last_hero = hero.name;
            }
            std::u16string written_hero = data->game.last_hero;
            port::ItemIcons item_icons = port::LoadIcons(data_folder / "pak/Assets/Items");
            for (const ShopItem& item : data->items) item_icons.emplace(item.code, item.icon);  // the forged ones too
            cSageMenu* drawing = nullptr;
            port::Campaign* campaign_shown = nullptr;
            double monster_shown = 0;  // seconds since the monster sheet was opened
            port::CreditsRoll credits_roll;
            std::optional<std::pair<Building, float>> built;  // building just erected and seconds elapsed
            std::unique_ptr<port::Puzzle> puzzle;
            const cHeadToHeadMenu* duel_shown = nullptr;  // the sheet shows the heroes chosen for the duel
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
                // The battle drawing is below the screens (port::Battle).
                for (const char* name : {"img_grid", "img_gamechar0", "img_gamechar1", "img_tmsg", "img_pmsg",
                                         "img_psys", "img_help_gm", "img_help_sp"}) {
                    if (tag == name) return true;
                }
                // The map is below the screens (port::Campaign).
                if (tag == "img_campaign_map" || tag == "img_tmsg_map" || tag == "img_campaignpopup" ||
                    tag == "img_conversationbg") {
                    return true;
                }
                // The scroll of the quest messages ([Hypothesis] still, without the animated opening).
                if (tag == "img_openingscroll") {
                    // [Read] 0x0013f258: with the scroll open a single piece, at the centre of the screen.
                    graphics.Sheet("Assets/Graphics/Scroll.png", {0, 0, 176.5f, 128}, {256, 229, 512, 371});  // half-size image
                    return true;
                }
                if (tag == "img_questreward") {
                    // [Read] 0x00142028 and 0x00141828: lines every 28 points, centred; background and 24-point icon.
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
                    // [Verified] 0x00139e90: the monster twice at 350 points at the bottom, on the right mirrored; it
                    // slides in for one second.
                    const auto* info = dynamic_cast<const cMonsterInfoMenu*>(drawing);
                    if (!info) return true;
                    const std::string portrait = port::MonsterPortrait(data_folder / "pak/Assets", info->monster());
                    const float offset = 350 * static_cast<float>(std::max(0.0, 1 - monster_shown));
                    graphics.Sheet(portrait, {0, 0, 256, 256}, {-offset, kHeight - 350, 350, 350});
                    graphics.Sheet(portrait, {0, 0, 256, 256}, {kWidth - 350 + offset, kHeight - 350, 350, 350}, true);
                    return true;
                }
                if (tag == "img_encounter") {
                    const auto* info = dynamic_cast<const cMonsterInfoMenu*>(drawing);
                    const SaveHero* hero = port::CurrentHero(data->game);
                    if (!info) return true;
                    // They slide in for one second, as the two of the original.
                    constexpr float kFigure = 493;  // the size the user chose
                    const float offset = kFigure * static_cast<float>(std::max(0.0, 1 - monster_shown));
                    const float top = target.y + target.h - kFigure;
                    if (hero) {
                        graphics.Sheet(std::string(hero->portrait.begin(), hero->portrait.end()), {0, 0, 256, 256},
                                       {target.x - offset, top, kFigure, kFigure});
                    }
                    graphics.Sheet(port::MonsterPortrait(data_folder / "pak/Assets", info->monster()), {0, 0, 256, 256},
                                   {target.x + target.w - kFigure + offset, top, kFigure, kFigure}, true);
                    return true;
                }
                if (tag == "img_credits") {
                    credits_roll.Draw(graphics, target);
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
                // Inventory and points show their hero, who in the two-player duel may not be the current one.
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
            // The new hero's name is typed on the keyboard (in the game there is an on-screen keyboard).
            bool typing = false;  // the hero's name is being written
            graphics.SetKeyCaps([&](const std::string& tag) {
                std::vector<std::string> caps = device.keyboard() ? bindings.Caps(tag) : std::vector<std::string>{};
                // While writing, the letter keys write: only Enter and Esc still stand for pad buttons.
                if (typing && !caps.empty()) {
                    caps = {tag == "img_gamepad_a" ? "ENTER" : tag == "img_gamepad_b" ? "ESC" : ""};
                }
                return caps;
            });
            bool info = false;  // "More info" box open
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
            // With --shot no audio.
            port::Audio audio;
            // For the tests: SDL_AUDIO_DRIVER=dummy and SDL_LOGGING=app=debug show what would be played.
            if ((shot.empty() || SDL_getenv("SDL_AUDIO_DRIVER")) && !audio.Open(data_folder)) SDL_Log("audio not available: %s", SDL_GetError());
            // Music according to the situation, with the volumes of the settings.
            bool credits = false;  // the credits were already open
            const auto hear = [&](double seconds) {
                audio.SetVolumes(data->game.options.music_volume, data->game.options.sfx_volume, voices,
                                 campaign_shown && campaign_shown->playing_scene());
                MusicSituation music;
                // [Verified] the initial theme starts already with the title screen.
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
                // [Read] cCreditsMenu::vf19: asks for the conversation theme, which without speakers is the default
                // one.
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
            // The title ("press to continue") takes the place of the screens; once closed, the main menu returns.
            const auto open_splash = [&] {
                close_all();
                stack.Open(std::make_unique<cSplashMenu>([] {}));
                Track(stack, open);
            };
            std::optional<port::Battle::Lesson> next_lesson;  // the lessons of the coming quest battle
            // The battle takes the place of the screens.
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
                    SDL_Log("battle not prepared: %s", monster.c_str());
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
                // [Hypothesis] the limit chosen in the menu (16, 12, 8 or 4 seconds) applies to all battles.
                static constexpr int kTurnSeconds[5] = {0, 16, 12, 8, 4};
                session.battle->SetTurnSeconds(kTurnSeconds[std::clamp(data->game.time_limit, 0, 4)]);
                if (cSageMenu* menu = stack.Top()) {
                    // [Planned] time, hint and turn marker.
                    for (const char* widget : {"icon_hint", "icon_ltimebg", "icon_rtimebg", "icon_turnmarker1",
                                               "str_ltime", "str_rtime", "icon_turnmarker2", "icon_help_ly",
                                               "icon_help_ry", "str_help_ly",
                                               "str_help_ry", "butt_close", "butt_mini"}) {
                        if (Widget* found = menu->Layout().Find(widget)) found->visible = false;
                    }
                }
                // [Read] 0x0010fa60: the siege and the keeper of a rune open with their explanation. Under the notice
                // the battle is stopped: the life bars are seen already full.
                if (title == "[SIEGE]" || name == data->game.Text("[RUNEKEEPER]")) session.battle->FillLife();
                if (title == "[SIEGE]") {
                    stack.Open(std::make_unique<cMessageMenu>("[SIEGE]", "[SIEGE_HELP]"));
                } else if (name == data->game.Text("[RUNEKEEPER]")) {
                    stack.Open(std::make_unique<cMessageMenu>("[RUNEKEEPER]", "[RUNE_HELP]"));
                }
                Track(stack, open);
            };
            port::Campaign* back_to_map = nullptr;
            // [Verified in game by the user] after forge, study and training you go back to the Citadel menu.
            int citadel = -1;  // the hero for whom to reopen it
            const auto back_to_citadel = [&] {
                if (citadel < 0) return;
                stack.Open(std::make_unique<cCityMenu>(std::exchange(citadel, -1)));
                Track(stack, open);
            };
            // The game without opponent takes the place of the screens; then you go back to where you came from. How to
            // redo the last trial ("Retry"): it is run on the next round, outside the window that asks for it.
            std::function<void()> retry, pending_retry;
            const auto begin_puzzle = [&](std::unique_ptr<port::Puzzle> made, std::function<void(bool)> done) {
                if (!made) {
                    SDL_Log("trial not prepared");
                    return;
                }
                close_all();
                puzzle = std::move(made);
                // Portraits and rules of the screen: the file states fixed images that the game replaces.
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
                // Whoever leaves from the pause does not see the end-of-trial notices.
                screen->OnAbandon([&] { puzzle->SetAbandoned(); });
                // [Read] 0x0012c9c0, 0x00152e68, 0x00102a68: "Victory!" with its message, or "Defeat!" with "Retry"
                // (cross) or "Done" (triangle).
                cPuzzleMenu* shown = screen.get();
                shown->OnOver([&, shown](bool won) {
                    // [Read] 0x00102a68, 0x0012c9c0, 0x00152e68: the trials ask for the outcome track too.
                    audio.RequestMusic(won ? MusicState::Victory : MusicState::Defeat);
                    audio.Play(won ? "snd_victory" : "snd_defeat");
                    audio.Play(won ? "snd_voice_victory" : "snd_voice_defeat");
                    const std::string fail = puzzle->capture() ? "[CAPTURE_FAIL]"
                                             : puzzle->forge() ? "[FORGEITEMS_FAIL]"
                                                               : "[RESEARCHSPELLS_FAIL]";
                    // [Read] 0x00102a68 and 0x0019b2d8: in a successful capture the message is the creature's name.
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
                // [Verified in game] the forge opens with the objective box; [Hypothesis] the other two too. [Verified
                // in game] in the study the box has no title.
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
            std::function<bool(const std::string&)> open_tutorial;  // the hints, created further on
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
            // When the campaign battle is over you go back to the map.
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
                // [Hypothesis] for the Quick Action a random monster among those of the hero's level. [Verified in
                // game] the monster fights at its base level (three cases out of three with a level 29 hero: 24, 26,
                // 28).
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
            // The pad buttons while writing the name.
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
                    // The abandoned battle counts (in the two-player duel not tried: it is not counted).
                    if ((request.kind == Kind::AbandonBattle || request.kind == Kind::LeaveGame) && session.battle &&
                        !session.battle->Duel()) {
                        session.battle->Abandon(saved_hero(session.hero));
                        data->Save();
                    }
                    // [Verified in game] going back to single player the button you started from is chosen.
                    if (request.kind == Kind::InstantBattle) single_focus = "butt_instantaction";
                    else if (request.kind == Kind::ChosenBattle) single_focus = "butt_chooseopponent";
                    // [Verified in game] leaving the pause of a training goes to the map.
                    if (request.kind == Kind::AbandonBattle) citadel = -1;
                    if (request.kind == Kind::AbandonBattle && session.done) {
                        close_all();
                        resume(false);
                    } else if (request.kind == Kind::LeaveGame) {
                        campaign.Stop();
                        citadel = -1;
                        close_all();
                        // [Verified in game] "Quit game" leads to the main menu.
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
                        // The difficulty is found again among the combinations of the runes owned.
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
                                    // [Hypothesis] the name: base and modifier item, then the power ("%s of the Lake").
                                    const std::string key = "[RUNE_" + base + "_" + modifier + "_NAME]";
                                    const std::string item = data->game.Text(key);
                                    std::string full = data->game.Text("[RUNE_" + power + "_HELP]");
                                    const std::size_t at = full.find("%s");
                                    if (item != key && at != std::string::npos) shown = full.replace(at, 2, item);
                                }
                            }
                        }
                        // The texts are UTF-8.
                        std::u16string name;
                        const char* next = shown.c_str();
                        for (Uint32 c = SDL_StepUTF8(&next, nullptr); c; c = SDL_StepUTF8(&next, nullptr)) {
                            name += static_cast<char16_t>(c);
                        }
                        const std::string power = data->game.Text("[ITEM_" + code + "_POWER]");
                        retry = [&, code, index, name, power, difficulty] {
                            begin_puzzle(port::Puzzle::Forge(index, name, power, difficulty, seed++),
                                         [&, code, index](bool won) {
                                             // Whoever already had it does not receive another.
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
                        // [Hypothesis] you fight against the mount's monster at the level reached; on winning it goes
                        // up by one. [Planned] the time limit per turn.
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
                    } else if (request.kind == Kind::OpenRecompSettings) {
                        recomp_settings_asked = true;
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
                                    // Port, at the user's request: in the duel a random one starts.
                                    static_cast<int>(name_random() % 2));
                        if (session.battle) {
                            session.rival = second;
                            session.handicap = request.scale;
                            // Port: the duel has its own time limit, with three more choices.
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
                        SDL_Log("request not yet carried out: %d %s", static_cast<int>(request.kind),
                                request.screen.c_str());
                    }
                }
                // Without other screens: after the battle to single player, otherwise to the main menu.
                if (session.reported && session.battle && session.battle->Duel() &&
                    (!stack.Top() || dynamic_cast<cMainMenu*>(stack.Top()))) {
                    // Port, at the user's request: when the duel is over (also going through the records) you go back
                    // to the choice of the heroes, with those just used.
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
                    // [Verified] the skill points are spent with the map already back in the background.
                    const int hero = level->hero();
                    stack.Close(stack.Top()->Name());
                    resume(session.won);
                    stack.Open(std::make_unique<cLevelUpMenu>(hero));
                    Track(stack, open);
                } else if (const auto* solo_level = dynamic_cast<const cLevelUpMenu*>(stack.Top());
                           solo_level && session.reported && !session.done && session.battle) {
                    // [Verified in game] after a quick action too the menu is already behind.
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
            // With --shot the hints appear only with the `tutorials` test key.
            bool hints = shot.empty();
            std::vector<std::string> announced;  // the screens the hints know about
            open_tutorial = [&](const std::string& name) { return hints && tutorial.Open(name); };
            tutorial_shown = [&] { return tutorial.visible() && tutorial.modal(); };
            tutorial.SetCompleter([&](const std::string& code) { campaign.CompleteQuest(code); });
            const auto sync_tutorial = [&] {
                if (!hints || campaign.playing_scene()) return;  // under a scene they would not be seen
                const auto* details = dynamic_cast<const cHeroDetailsMenu*>(stack.Top());
                // The per-hero hints apply to the chosen hero (`last_hero`, like `HeroPanel`), not to the first.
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
            overlay.SetVersion("v" WARGSTONE_VERSION);
            // The logo is next to the executable (copied by the build).
            if (const char* base = SDL_GetBasePath()) {
                overlay.SetLogo(std::filesystem::path(reinterpret_cast<const char8_t*>(base)) / "logo.png");
            }
            // Port addition: the debug menu (F12) lists the key combinations for the checks.
            port::SettingsOverlay debug;
            if (const char* base = SDL_GetBasePath()) {
                debug.SetLogo(std::filesystem::path(reinterpret_cast<const char8_t*>(base)) / "logo.png");
            }
            debug.SetTexts("Debug", "F12 close");
            const auto menu_open = [&] { return overlay.open() || debug.open(); };
            Uint64 notice_until = 0;  // as long as the name of the backgrounds chosen with Ctrl+B stays on screen
            const auto backdrops_name = [&] {
                static constexpr const char* kNames[] = {"Off", "Original art", "Remastered"};
                return port::Tr(rebuilt() ? kNames[dialogs] : wide ? "Rebuilt mode only" : "16:9 only");
            };
            // Ctrl+B: switches from the original backgrounds to the remastered ones and back, also with a dialogue
            // open.
            const auto cycle_backdrops = [&] {
                if (overlay.open() || remaster.state() != port::Remaster::State::Idle) return;
                if (!rebuilt()) {  // in 4:3, or stretched, it has no effect: we only say why
                    notice_until = SDL_GetTicks() + 2000;
                    return;
                }
                const int before = dialogs;
                dialogs = dialogs == 1 ? 2 : 1;
                if (dialogs == 2 && !remaster.Ready()) {
                    // The backgrounds are missing: they are prepared as from the F1 menu, which shows the progress.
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
                      {"Difficulty",  // applies from the next battle: the current one already has its own
                       [&] { return data->game.Text("[AILEVEL" + std::to_string(data->game.difficulty) + "]"); },
                       [&](int step) {
                           data->game.difficulty = (data->game.difficulty + (step < 0 ? 2 : 1)) % 3;
                           // The "Single player" drop-down, if open, follows.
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
                           static constexpr const char* kNames[] = {"No", "After 5 seconds", "After 10 seconds", "After 20 seconds",
                                                            "After 30 seconds"};
                           return port::Tr(kNames[hint]);
                       },
                       [&hint, &save_settings](int step) {
                           hint = (hint + (step < 0 ? 4 : 1)) % 5;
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
                    {"Sound", {volume("Music", options.music_volume), volume("Effects", options.sfx_volume), volume("Voices", voices)}},
                    {"Controls", std::move(controls)},
                    {"Mods",
                     {{"16:9 mode",
                       [&rebuilt_mode, &wide] {
                           const std::string name = port::Tr(rebuilt_mode ? "Rebuilt" : "PS2 original");
                           return wide ? name : name + " (" + port::Tr("16:9 only") + ")";
                       },
                       [&rebuilt_mode, &save_settings](int) {
                           rebuilt_mode = !rebuilt_mode;
                           save_settings();
                       },
                       true},
                      {"16:9 dialogues",
                       [&] {
                           static constexpr const char* kNames[] = {"Off", "Original art", "Remastered"};
                           const std::string name = port::Tr(kNames[dialogs]);
                           return dialogs && !rebuilt() ? name + " (" + port::Tr(wide ? "Rebuilt mode only" : "16:9 only") + ")" : name;
                       },
                       [&](int step) {
                           const int before = dialogs;
                           dialogs = (dialogs + (step < 0 ? 2 : 1)) % 3;
                           // The first time the backgrounds must be prepared: the choice is saved only when the work
                           // succeeds.
                           if (dialogs == 2 && !remaster.Ready()) {
                               dialogs_before = before;
                               remaster.Start();
                           } else {
                               save_settings();
                           }
                       }},
                      yes_no("Path trail", trail)}},
                });
                overlay.SetPopup(
                    [&]() -> std::optional<port::OverlayPopup> {
                        using State = port::Remaster::State;
                        if (remaster.state() == State::Running) {
                            return port::OverlayPopup{port::Tr("Improving backdrops"),
                                                      std::to_string(remaster.done()) + " / " +
                                                          std::to_string(remaster.total()),
                                                      port::Tr("Esc cancels")};
                        }
                        if (remaster.state() != State::Failed) return std::nullopt;
                        const char* reason = remaster.problem() == port::Remaster::Problem::Tool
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
            // Port addition: the position in the list is the player (0 the first pad, 1 the second); a disconnected one
            // leaves the position empty, which the next connected one takes.
            std::vector<SDL_Gamepad*> pads;
            const auto add_pad = [&pads](SDL_JoystickID id) {
                SDL_Gamepad* pad = SDL_OpenGamepad(id);
                if (!pad || std::ranges::find(pads, pad) != pads.end()) return;
                if (const auto empty = std::ranges::find(pads, nullptr); empty != pads.end()) *empty = pad;
                else pads.push_back(pad);
            };
            int input_pad = -1;          // the pad of the current button; -1 the keyboard
            bool virtual_pads = false;   // test with --keys: `p1:KEY` and `p2:KEY`
            bool ready[2] = {};          // two-player duel: who has already pressed "Start battle"
            std::string start_text[2];   // the writing of their button, while it shows "Ready!"
            // The pad that opened inventory or points from the duel sheet: until they are closed only it answers
            // ([Read] 0x00120368, 0x0012f958). -1 no restriction.
            int duel_owner = -1;
            const auto two_pads = [&] {
                return virtual_pads || pads.size() - static_cast<std::size_t>(std::ranges::count(pads, nullptr)) >= 2;
            };
            // In the duel with two pads the board answers only whoever is on turn; the pause both.
            const auto allowed = [&](int pad, const std::string& key) {
                if (dynamic_cast<cHeadToHeadMenu*>(stack.Top())) duel_owner = -1;  // back to the sheet
                if (pad >= 0 && duel_owner >= 0 && pad != duel_owner && two_pads()) return false;
                return pad < 0 || key == "start" || !two_pads() || !session.battle || !session.battle->Duel() ||
                       !dynamic_cast<cGameMenu*>(stack.Top()) || pad == session.battle->Current();
            };
            // Port addition, at the user's request: the keyboard's Esc goes back while there is something to close, and
            // otherwise opens the pause, where the game has one (map, battle, trials). The pad's triangle stays as is.
            const auto escape_key = [&]() -> std::string {
                if (overlay.open() || debug.open() || typing || info || !drop.widget.empty()) return "b";
                cSageMenu* top = stack.Top();
                if (dynamic_cast<cPauseMenu*>(top)) return "resume";  // the pause has no button that goes back
                bool idle = false;
                if (auto* game = dynamic_cast<cGameMenu*>(top)) {
                    idle = game->mode() == cGameMenu::Mode::Grid;  // no gem, spell or target chosen
                } else if (auto* trial = dynamic_cast<cPuzzleMenu*>(top)) {
                    idle = !trial->selected();
                } else if (dynamic_cast<cMapMenu*>(top)) {
                    idle = !campaign.ChoosingQuest();
                }
                return idle ? "start" : "b";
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
                        stack.Run([](cSageMenu& menu) { menu.OnCommand(666); });  // the invisible pad of the screen
                    }
                    return;
                }
                if (key == "resume") {
                    audio.Play("snd_buttdown");
                    stack.Run([](cSageMenu& menu) { menu.OnCommand(0); });  // "Resume game"
                    Track(stack, open);
                    serve();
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
                    // The ✕ that closes a blocking box does not reach the screen below.
                    const bool modal = tutorial.modal();
                    if (key == "a" && modal) audio.Play("snd_buttdown");
                    if (key == "a") tutorial.Click();
                    if (modal || tutorial.modal() || (key == "a" && tutorial.visible())) return;
                }
                // [Read] cOppTuteMenu::vf23: the balloon of a suggested move is closed by using the board.
                if (key == "a" && session.battle && dynamic_cast<cGameMenu*>(stack.Top())) bubble.reset();
                // "More info" (circle). In the skills the box follows the choice ([Verified in game]); elsewhere any
                // button closes it.
                const bool abilities = stack.Top() && (dynamic_cast<cBuyStatsMenu*>(stack.Top()) ||
                                                       dynamic_cast<cLevelUpMenu*>(stack.Top()));
                // [Verified in game] in the shop the box stays, follows the choice and the other buttons act.
                const bool shop = stack.Top() && dynamic_cast<cShopMenu*>(stack.Top());
                if (info && shop && key == "y") {
                    info = false;
                    return;
                }
                if (shop && key == "b") info = false;  // leaving the shop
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
                // Two-player duel. With two pads each changes their own hero (L1/R1 or d-pad) and the battle starts
                // when both have pressed ✕ ([Read] 0x0011dc88). With a single pad or the keyboard ([Hypothesis] of the
                // port): L1/R1 the first hero, left and right the second, ✕ starts.
                if (auto* head = dynamic_cast<cHeadToHeadMenu*>(stack.Top()); head && drop.widget.empty()) {
                    const bool split = two_pads() && input_pad >= 0;
                    if (split && input_pad > 1) return;
                    // With a single pad or the keyboard inventory and points are the first hero's.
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
                // The open drop-down takes the keys.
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
                // The pad drop-downs have a button of their own (the triggers).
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
                    // During the animations you can only pause.
                    // Run postpones the release of the closed menus: the move can end the battle and close `game`.
                    stack.Run([&](cSageMenu&) {
                        const bool aiming = game->mode() == cGameMenu::Mode::Target;
                        std::string pressed_key = key;
                        // Port: the second player of the duel has their spells on the right, so L1 (left) shows the
                        // opponent's and R1 their own.
                        if (session.battle->Duel() && session.battle->Current() == 1) {
                            if (key == "left_bumper") pressed_key = "right_bumper";
                            else if (key == "right_bumper") pressed_key = "left_bumper";
                        }
                        if (!session.battle->Busy() || key == "start") PressInBattle(*game, pressed_key);
                        // [Read] 0x00113a28: the spell asks to choose a target.
                        if (!aiming && game->mode() == cGameMenu::Mode::Target) audio.Play("snd_extrainput");
                    });
                } else if (dynamic_cast<cPuzzleMenu*>(stack.Top()) && key == "start") {
                    stack.Open(std::make_unique<cPauseMenu>());  // [Verified in game]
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
                    // [Read] vf23/vf24: scrolling these lists plays a button release.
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
            // Advances the battle: steps to show, monster's move, end screen.
            double release = 0;  // the button release sounds a moment after the press
            // Opacity of the two map boxes in 16:9 (left, right).
            std::array<float, 2> box_fade{1, 1};
            float hud_fade = 1;  // both boxes, away during the encounter
            // The mouse, in page points; on the map, whether it is on a box or a button.
            float pointer_x = -1, pointer_y = -1;
            bool map_over_ui = false;
            const auto update = [&](double seconds) {
                if (!shot.empty()) hear(seconds);
                for (const std::string& tag : stack.TakeSounds()) {
                    if (tag == "snd_buttup") release = 0.1;
                    else audio.Play(tag);
                }
                if (release > 0 && (release -= seconds) <= 0) audio.Play("snd_buttup");
                monster_shown = stack.Find("MonsterInfoMenu") ? monster_shown + seconds : 0;
                if (auto* names = dynamic_cast<cCreditsMenu*>(stack.Find("CreditsMenu"))) {
                    if (credits_roll.finished()) {
                        credits_roll.Close();
                        static_cast<cSageMenu*>(names)->OnCommand(0);
                    } else if (credits_roll.open()) credits_roll.Update(seconds);
                    else credits_roll.Open(data_folder, names->ending() ? data->game.Text("[THE_END]") : std::string());
                } else {
                    credits_roll.Close();
                }
                // Port: in 16:9 the boxes at the top of the map, with their keys, fade away during the encounter.
                const float hud_step = static_cast<float>(seconds) / 0.4f;
                hud_fade += std::clamp((rebuilt() && stack.Find("MonsterInfoMenu") ? 0.0f : 1.0f) - hud_fade, -hud_step, hud_step);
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
                    // First the screens already open: one of their events would close the lesson's hint.
                    if (!calls.empty() && after_screens) after_screens();
                    for (const std::string& call : calls) {
                        if (call.starts_with("TUTORIAL_OPEN ")) open_tutorial(call.substr(14));
                        else if (auto parsed = ParseBubble(call, data->game)) bubble = std::move(parsed);
                    }
                }
                // Here too: trails and effects start before drawing (with `--shot` it is not drawn at every step).
                if (session.battle) session.battle->SetWide(rebuilt());
                if (puzzle) puzzle->SetWide(rebuilt());
                if (!session.battle) {
                    // The games without opponent: animations, then the possible closing.
                    if (puzzle) {
                        if (auto* solo = dynamic_cast<cPuzzleMenu*>(stack.Top())) {
                            puzzle->Update(seconds * kSpeeds[speed], *solo);
                            stack.Run([solo](cSageMenu&) { solo->Tick(); });
                        }
                    }
                    if (pending_retry) std::exchange(pending_retry, {})();
                    campaign.SetWide(rebuilt());  // here too: with `--shot` it is not drawn at every step
                    campaign.Update(seconds);
                    for (const bool right : {false, true}) {
                        // The box under which the cursor or the hero are lets the map show through, in a quarter of a
                        // second.
                        const port::Area area = port::MapBox(right, true);
                        const SDL_FRect box{static_cast<float>(area.x), static_cast<float>(area.y),
                                            static_cast<float>(area.width), static_cast<float>(area.height)};
                        // Port: the box under the mouse stays solid, to be clicked.
                        const bool pointed = map_over_ui && port::MapBox(right, true).Holds(pointer_x, pointer_y);
                        const float goal = !pointed && campaign.MapUnder(box, right) ? 0.35f : 1;
                        const float step = static_cast<float>(seconds) * 0.65f / 0.25f;
                        box_fade[right] += std::clamp(goal - box_fade[right], -step, step);
                    }
                    Track(stack, open);
                    serve();
                    return;
                }
                auto* game = dynamic_cast<cGameMenu*>(stack.Top());
                if (!game && !session.menu_done) return;  // pause
                session.battle->Update(seconds * kSpeeds[speed]);
                // Not in the two-player duel, nor over the lesson's hints.
                const bool waiting = hint != 0 && game && !bubble && !session.battle->Duel() && !session.battle->Over() &&
                                     !session.battle->Busy() && !session.battle->Starting() &&
                                     session.battle->Current() == 0;
                hint_idle = waiting ? hint_idle + seconds : 0;
                session.battle->SetHint(waiting && hint_idle >= kHintAfter[hint], seconds);
                if (game) game->SetStarting(session.battle->Starting());
                if (game && session.battle->CountDown(seconds)) {
                    stack.Run([game](cSageMenu&) { game->Button(cGameMenu::Pad::Cancel); });
                }
                if (game && session.battle->turn_seconds() > 0) {
                    // [Verified in game] the shield is on the side of the mover, always with two digits.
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
                        session.pause = 1.0;  // [Read] 0x001aa1d8: the red ring stays one second
                    } else if (session.pause <= 0) {
                        game->PlayEnemy();
                        Track(stack, open);
                    }
                } else if (session.battle->Over() && !session.reported) {
                    session.reported = true;
                    if (game) stack.Close("GameMenu");
                    // [Read] 0x00159ca0 and 0x0015b3e8: the score is always computed; only two-player duels and single
                    // player battles go into the ranking (not quests, captures, training).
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
                        // The duel does not change the heroes.
                        audio.RequestMusic(MusicState::Victory);  // [Read] cVictoryMenu::vf19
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
            float ui_shift = 0;  // how far right the 4:3 screens are drawn (16:9)
            port::EdgeGlow edge_glow;
            const auto draw = [&] {
                // The hints on how to write with the pad are of no use to who writes on the keyboard. The menu shows
                // them again at every letter, so they are set here.
                if (auto* create = dynamic_cast<cCreateHeroMenu*>(stack.Top()); typing && create) {
                    for (const char* hint : {"icon_hlp0", "str_hlp0", "icon_hlp1", "str_hlp1", "icon_hlp2", "str_hlp2"}) {
                        if (Widget* widget = create->Layout().Find(hint)) widget->visible = !device.keyboard();
                    }
                }
                if (std::exchange(recomp_settings_asked, false) && !overlay.open()) handle("f1");
                graphics.BeginFrame(SDL_GetTicks());
                SDL_SetRenderTarget(renderer, page);
                SDL_SetRenderDrawColor(renderer, 0, 0, 0, 255);
                SDL_RenderClear(renderer);
                // [Hypothesis] below the screens the common background (cStartupBackdropMenu, without a file).
                // Port: the button below "Settings", as far from it as "Records" is from "Multiplayer". Command 0 is the
                // quit of the original screen, with its confirmation, which on PS2 has no button.
                if (cSageMenu* main_menu = stack.Find("MainMenu")) {
                    cMenu& layout = main_menu->Layout();
                    if (const Widget* settings_button = layout.Find("butt_settings"); settings_button && !layout.Find("butt_quit")) {
                        // The step between two buttons of the screen; "Recomp Settings" and "Quit game" form a group
                        // of their own, a gap below "Settings".
                        int step = 1 << 20;
                        for (const Widget& other : layout.Widgets()) {
                            const int distance = settings_button->y - other.y;
                            if (other.name.rfind("butt_", 0) == 0 && distance > 0) step = std::min(step, distance);
                        }
                        if (step == 1 << 20) step = settings_button->height + 6;
                        Widget recomp = *settings_button;
                        recomp.name = "butt_recomp";
                        recomp.id = 101;  // port command, see cMainMenu
                        recomp.y += step + 30;
                        recomp.key.clear();
                        Widget quit = recomp;
                        quit.name = "butt_quit";
                        quit.id = 0;
                        quit.y += step;
                        recomp.attributes["gp_up"] = "butt_settings";
                        recomp.attributes["gp_down"] = "butt_quit";
                        quit.attributes["gp_up"] = "butt_recomp";
                        quit.attributes["gp_down"] = "butt_singleplayer";
                        layout.Find("butt_settings")->attributes["gp_down"] = "butt_recomp";
                        layout.Find("butt_singleplayer")->attributes["gp_up"] = "butt_quit";
                        layout.Widgets().push_back(std::move(recomp));
                        layout.Widgets().push_back(std::move(quit));
                    }
                    if (Widget* recomp = layout.Find("butt_recomp")) {
                        recomp->visible = recomp->enabled = quit_button;
                        recomp->text = port::Tr("Recomp Settings");
                    }
                    if (Widget* quit = layout.Find("butt_quit")) {
                        quit->visible = quit->enabled = quit_button;
                        quit->text = port::Tr("Quit game");  // every frame: the language can change
                        if (!quit_button && (main_menu->Focus() == "butt_quit" || main_menu->Focus() == "butt_recomp")) {
                            main_menu->SetFocus("butt_settings");
                        }
                    }
                }
                campaign.SetWide(rebuilt());
                campaign.SetGlowPath(trail);
                const bool map_wide = rebuilt() && !session.battle && campaign.active() && !campaign.playing_scene() &&
                                      MapInSight(stack, open);
                const bool minigame = !session.battle && std::any_of(open.begin(), open.end(), [&](const std::string& name) {
                    return dynamic_cast<const cPuzzleMenu*>(stack.Find(name)) != nullptr;
                });
                // The screens with a whole background as wide as 4:3 (victory, monster sheet) go between two black
                // bands.
                const bool backdrop = std::any_of(open.begin(), open.end(), [&](const std::string& name) {
                    cSageMenu* menu = stack.Find(name);
                    // Over the map the monster sheet lets it show (see Render).
                    if (!menu || (map_wide && name == "MonsterInfoMenu")) return false;
                    if (session.battle && name == "VictoryMenu") return false;  // over the battle, likewise
                    const auto& widgets = menu->Layout().Widgets();
                    return std::any_of(widgets.begin(), widgets.end(), [](const Widget& widget) {
                        return widget.graphic == "img_backdrop_fading";
                    });
                });
                // The dialogue in 16:9 covers everything, whatever screen it has below.
                const bool talking = rebuilt() && dialogs > 0 && !session.battle && campaign.active() &&
                                     dynamic_cast<cConversationMenu*>(stack.Top());
                campaign.SetWideDialogs(talking, rebuilt() && dialogs == 2 ? &remaster : nullptr);
                // The story scenes follow the same choice.
                const bool sliding = rebuilt() && dialogs > 0 && !session.battle && campaign.active() && campaign.playing_scene();
                campaign.SetWideScenes(sliding);
                remaster.Poll();
                // The title, the main, single player and multiplayer menus, the records, the Citadel and the credits, also
                // with a window over them: in 16:9 their edges fade into the sides. What counts is the topmost screen as
                // wide as 4:3, talks and hints aside.
                std::string full;
                for (const std::string& name : open) {
                    cSageMenu* menu = stack.Find(name);
                    if (menu && menu->Layout().Width() >= kWidth && name != "ConversationMenu" && name != "TutorialMenu") {
                        full = name;
                    }
                }
                const bool glowing = rebuilt() && !backdrop && !session.battle && !campaign.playing_scene() && !minigame &&
                                     (full == "SplashMenu" || full == "MainMenu" || full == "SinglePlayerMenu" ||
                                      full == "HeadToHeadMenu" || full == "HiScoreMenu" || full == "CityMenu" || full == "CreditsMenu");
                const float shift =
                    talking || sliding || glowing || (rebuilt() && !backdrop && (session.battle || map_wide || minigame))
                        ? port::wide::kShift
                        : 0;
                page_width = kWidth + static_cast<int>(shift);
                scale = 1;
                int out_width = 0, out_height = 0;
                if (enhanced && SDL_GetRenderOutputSize(renderer, &out_width, &out_height) && out_width > 0 && out_height > 0) {
                    scale = std::min(static_cast<float>(out_width) / static_cast<float>(page_width),
                                     static_cast<float>(out_height) / kHeight);
                }
                // The page follows the window (resized, full screen).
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
                        scale = 1;  // too large for the video card: we stay on the page we have
                    }
                }
                SDL_SetRenderScale(renderer, scale, scale);
                if (session.battle) {
                    session.battle->SetWide(shift > 0);
                    session.battle->Draw(graphics, dynamic_cast<const cGameMenu*>(stack.Top()));
                } else if (campaign.active() && stack.Find("MapMenu")) {
                    campaign.DrawMap(graphics);
                } else if (minigame && puzzle) {
                    // [Verified in game] forge: background with one portrait; [Hypothesis] the same for the study, and
                    // the one with two portraits (Skin_Backdrop_Capture) for the capture.
                    puzzle->SetWide(shift > 0);
                    puzzle->DrawBackdrop(graphics);
                } else {
                    graphics.SetTransform(1, shift / 2);
                    graphics.Draw(DrawImage{"img_backdrop", 0, 0, kWidth, kHeight});
                    graphics.SetTransform();
                }
                // The sheet stays below inventory and points: heroes and "Ready!" apply then too.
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
                    // The second player is already in (also without heroes, where only the notice stays): the
                    // invitation to press ✕ goes away.
                    for (const char* widget : {"str_plr2login0", "str_plr2login1", "str_plr2login2", "icon_plr2login",
                                               "icon_plr2bg"}) {
                        if (Widget* found = head->Layout().Find(widget)) found->visible = false;
                    }
                }
                // The shop box is above it, also under the confirmation question.
                const std::array<float, 2> boxes{box_fade[0] * hud_fade, box_fade[1] * hud_fade};
                Render(stack, open, graphics, drawing, data_folder / "pak/Assets", data->game.heroes, drop.widget,
                       [&](cSageMenu& menu) {
                           if (info && dynamic_cast<cShopMenu*>(&menu)) port::DrawInfo(graphics, menu, data->game);
                       }, shift / 2,
                       &boxes);
                // The minigame bands pass over portraits and rules.
                graphics.SetTransform();
                // From 3 points inside the screen: the outermost columns of some pictures are half transparent (the
                // Citadel on the right) and would give a dark halo with a step.
                if (glowing) edge_glow.Draw(renderer, page, scale, shift / 2 + 3, kWidth - 6, kHeight);
                if (puzzle && dynamic_cast<cPuzzleMenu*>(stack.Top())) puzzle->DrawBanners(graphics);
                if (session.battle && dynamic_cast<cGameMenu*>(stack.Top())) session.battle->DrawBanners(graphics);
                ui_shift = shift / 2;
                graphics.SetTransform(1, shift / 2);
                if (info && stack.Top() && !dynamic_cast<cShopMenu*>(stack.Top())) {
                    port::DrawInfo(graphics, *stack.Top(), data->game);
                }
                sync_tutorial();
                if (!session.battle && campaign.active()) {
                    graphics.SetTransform(1, map_wide && !talking ? 0 : shift / 2);  // on the map they are already screen points
                    campaign.DrawOverlay(graphics);
                    graphics.SetTransform(1, shift / 2);
                }
                if (!drop.widget.empty() && stack.Top()) {
                    if (const Widget* widget = stack.Top()->Layout().Find(drop.widget)) {
                        port::DrawDropList(graphics, stack.Top()->Layout(), *widget, drop.chosen);
                    }
                }
                if (session.battle && dynamic_cast<cGameMenu*>(stack.Top())) {
                    // [Read] 0x001c32b0 (TUTORIAL_GLOW_WIDGET): the enemy's life box, widened by 60 and 30, blinks as
                    // long as the first explanation is there.
                    if (tutorial.current() == "Quest_T1") {
                        const float beat = 0.5f + 0.5f * std::sin(static_cast<float>(SDL_GetTicks()) / 200.0f);
                        graphics.SetTransform(1, shift);
                        graphics.Sheet("Assets/Graphics/InteractiveTutorial.png", {0, 437, 300, 75}, {667, 18, 364, 82},
                                       false, beat);
                    }
                    if (bubble) {
                        // The balloon moves as much as the point it indicates.
                        const float x = bubble->target.x + bubble->target.w / 2, y = bubble->target.y + bubble->target.h;
                        const SDL_FPoint at = shift > 0 ? port::wide::Place(x, y) : SDL_FPoint{x, y};
                        graphics.SetTransform(1, at.x - x, at.y - y);
                        DrawBubble(graphics, *bubble);
                    }
                }
                graphics.SetTransform(1, shift / 2);
                tutorial.Draw(graphics);
                // Port addition: two rings spinning in the bottom right corner say that a save has just been made
                // (version, size and position chosen by the user).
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
            // Port addition: the mouse. It moves the same focus and presses the same commands as pad and keyboard.
            // The topmost widget under the point, with its place on the screen.
            const auto under = [&](cSageMenu& menu, float x, float y) -> const Widget* {
                const auto* minigame = dynamic_cast<const cPuzzleMenu*>(&menu);
                const bool board = ui_shift > 0 && (minigame || dynamic_cast<const cGameMenu*>(&menu));
                const bool on_map = ui_shift > 0 && menu.Name() == "MapMenu";
                const std::vector<Widget>& widgets = menu.Layout().Widgets();
                for (auto it = widgets.rbegin(); it != widgets.rend(); ++it) {
                    if (!port::Clickable(*it)) continue;
                    // PC buttons of the file, not seen on screen: a click there would be a surprise.
                    if (it->name == "butt_close" || it->name == "butt_mini") continue;
                    port::Area area = port::WidgetArea(menu.Layout(), *it);
                    // The keyboard key is often wider than the pad symbol it stands for.
                    if (it->kind == WidgetKind::GamepadButton || it->kind == WidgetKind::Icon) {
                        const bool word = it->kind == WidgetKind::GamepadButton;
                        const SDL_FRect drawn = graphics.DrawnArea(
                            word ? it->Attribute("graphic_button") : it->graphic,
                            {static_cast<float>(menu.Layout().X() + it->x), static_cast<float>(menu.Layout().Y() + it->y),
                             static_cast<float>(word ? it->Number("buttonwidth") : it->width),
                             static_cast<float>(it->height)});
                        const int left = std::min(area.x, static_cast<int>(drawn.x));
                        area.width = std::max(area.x + area.width, static_cast<int>(drawn.x + drawn.w)) - left;
                        area.x = left;
                    }
                    if (menu.Name() == "MapMenu" && ui_shift > 0 && area.y >= 660 && area.x < 300) continue;  // not drawn
                    DrawCommand moved{false, {it->graphic, area.x, area.y, area.width, area.height}, {}};
                    if (on_map) PlaceOnMap(moved.image.x, moved.image.y);
                    if (board && minigame) {
                        PlaceOnPuzzle(moved, dynamic_cast<const cCaptureMenu*>(&menu) != nullptr);
                    } else if (board) {
                        PlaceInBattle(moved.image.x, moved.image.y);
                    }
                    const int shift_x = board || on_map ? 0 : static_cast<int>(ui_shift);
                    if (port::Area{moved.image.x + shift_x, moved.image.y, moved.image.width, moved.image.height}.Holds(x, y)) {
                        return &*it;
                    }
                }
                return nullptr;
            };
            // `click`: the left button; otherwise the pointer has only moved.
            const cSageMenu* entered_popup = nullptr;  // the place menu the pointer has been on
            // The scrollbar held by the mouse: the screen it belongs to and where the thumb was taken.
            std::string held_bar;
            float grab = 0;
            const auto scroll_to = [&](int first) {
                stack.Run([&](cSageMenu& menu) {
                    if (port::ScrollTo(menu, first)) audio.Play("snd_buttup");
                });
            };
            // A gem held with the button down, to drag it onto a neighbour; `drop_gem`: a press on the chosen one,
            // which releases it if the pointer does not leave.
            std::optional<port::Cell> held_gem;
            bool drop_gem = false;
            const auto act = [&](const std::function<void()>& action) {
                stack.Run([&action](cSageMenu&) { action(); });
                Track(stack, open);
                serve();
            };
            // The point of the 4:3 board under a point of the page.
            const auto board_cell = [&](float x, float y) {
                const SDL_FPoint at = ui_shift > 0 ? port::wide::ToBoard({x, y}) : SDL_FPoint{x, y};
                return port::BoardCell(at.x, at.y);
            };
            const auto release_bar = [&] {
                held_bar.clear();
                if (drop_gem) {
                    if (auto* game = dynamic_cast<cGameMenu*>(stack.Top()); game && game->mode() == cGameMenu::Mode::Gem) {
                        act([game] { game->Button(cGameMenu::Pad::Cancel); });
                    } else if (auto* solo = dynamic_cast<cPuzzleMenu*>(stack.Top()); solo && solo->selected()) {
                        act([solo] { solo->Confirm(); });
                    }
                }
                held_gem.reset();
                drop_gem = false;
            };
            // The battle under the pointer: board and boxes. False if there is neither there.
            const auto point_battle = [&](cGameMenu& game, float x, float y, bool click) {
                using Mode = cGameMenu::Mode;
                port::Battle& battle = *session.battle;
                const std::optional<port::Cell> cell = board_cell(x, y);
                if (cell) {
                    if (battle.Busy()) return true;
                    const int cx = cell->column + 1, cy = cell->row + 1;
                    if (held_gem) {  // dragging the chosen gem
                        if (*cell == *held_gem || game.mode() != Mode::Gem) return true;
                        const port::Cell to = port::Towards(*held_gem, *cell);
                        held_gem.reset();
                        drop_gem = false;
                        act([&] { game.Move(to.column + 1 - game.x(), to.row + 1 - game.y()); });
                        return true;
                    }
                    if (!click) {
                        act([&] { game.Point(cx, cy); });
                        return true;
                    }
                    bubble.reset();
                    const int away = std::abs(cx - game.x()) + std::abs(cy - game.y());
                    if (game.mode() == Mode::Gem && away == 1) {
                        act([&] { game.Move(cx - game.x(), cy - game.y()); });
                    } else if (game.mode() == Mode::Gem && away == 0) {
                        held_gem = cell;
                        drop_gem = true;
                    } else {
                        act([&] {
                            if (game.mode() == Mode::Gem) game.Button(cGameMenu::Pad::Cancel);
                            game.Point(cx, cy);
                            game.Button(cGameMenu::Pad::Confirm);
                        });
                        if (stack.Top() == &game && game.mode() == Mode::Gem) held_gem = cell;
                    }
                    return true;
                }
                if (held_gem) return true;
                const int mover = battle.Duel() && battle.Current() == 1 ? 1 : 0;
                for (int side = 0; side < 2; ++side) {
                    const float left = side == 0 ? 50.0f : 724.0f + 2 * ui_shift;
                    const bool enemy = side != mover;
                    const auto entry = port::PanelAt(battle, enemy, x - left, y - 50);
                    if (!entry) continue;
                    const bool aiming = game.mode() == Mode::Target;
                    act([&] {
                        if (click && aiming && entry->spell) game.Button(cGameMenu::Pad::Cancel);  // another spell
                        if (entry->spell) game.PointSpell(enemy, entry->index);
                        else game.PointPart(enemy, entry->part, entry->index);
                        if (click && entry->spell && !enemy && !battle.Busy()) {
                            game.Button(cGameMenu::Pad::Confirm);
                            if (game.mode() == Mode::Target) audio.Play("snd_extrainput");
                        }
                    });
                    return true;
                }
                act([&game] { game.PointAway(); });
                return false;
            };
            const auto point_puzzle = [&](cPuzzleMenu& solo, float x, float y, bool click) {
                const std::optional<port::Cell> cell = board_cell(x, y);
                if (!cell) return held_gem.has_value();
                const int cx = cell->column, cy = cell->row + 1;
                if (held_gem) {
                    if (*cell == *held_gem || !solo.selected()) return true;
                    const port::Cell to = port::Towards(*held_gem, *cell);
                    held_gem.reset();
                    drop_gem = false;
                    act([&] { solo.Move(to.column - solo.x(), to.row + 1 - solo.y()); });
                    return true;
                }
                if (!click) {
                    act([&] { solo.Point(cx, cy); });
                    return true;
                }
                const int away = std::abs(cx - solo.x()) + std::abs(cy - solo.y());
                if (solo.selected() && away == 1) {
                    act([&] { solo.Move(cx - solo.x(), cy - solo.y()); });
                } else if (solo.selected() && away == 0) {
                    held_gem = cell;
                    drop_gem = true;
                } else {
                    act([&] {
                        if (solo.selected()) solo.Confirm();
                        solo.Point(cx, cy);
                        solo.Confirm();
                    });
                    if (stack.Top() == &solo && solo.selected()) held_gem = cell;
                }
                return true;
            };
            // The arrows step by one row; the rest of the bar takes the thumb.
            const auto press_scrollbar = [&](cSageMenu& menu, float x, float y) {
                const std::optional<port::ScrollBar> bar = port::FindScrollbar(menu);
                if (!bar || !bar->area.Holds(x - ui_shift, y)) return false;
                if (y < static_cast<float>(bar->area.y + bar->Side())) {
                    scroll_to(bar->first - 1);
                } else if (y >= static_cast<float>(bar->area.y + bar->area.height - bar->Side())) {
                    scroll_to(bar->first + 1);
                } else {
                    held_bar = menu.Name();
                    const float from_top = y - static_cast<float>(bar->ThumbTop());
                    grab = from_top >= 0 && from_top < static_cast<float>(bar->Side())
                               ? from_top
                               : static_cast<float>(bar->Side()) / 2;  // beside the thumb: it jumps there
                    scroll_to(bar->RowAt(y - grab));
                }
                return true;
            };
            const auto point = [&](float x, float y, bool click) {
                pointer_x = x, pointer_y = y;
                if (overlay.open() || debug.open()) {
                    (overlay.open() ? overlay : debug).Point(graphics, x - ui_shift, y, click);
                    return;
                }
                cSageMenu* top = stack.Top();
                if (!top) return;
                if (!drop.widget.empty()) {
                    const Widget* widget = top->Layout().Find(drop.widget);
                    const int entry = widget ? port::DropEntryAt(top->Layout(), *widget, x - ui_shift, y) : -1;
                    if (entry >= 0) drop.chosen = entry;
                    if (click) handle(entry >= 0 ? "a" : "b");
                    return;
                }
                if (dynamic_cast<cSplashMenu*>(top) || info) {  // any click goes on
                    if (click) handle("a");
                    return;
                }
                sync_tutorial();
                if (tutorial.visible() && tutorial.modal()) {
                    if (click) handle("a");
                    return;
                }
                if (!held_bar.empty()) {  // dragging: nothing else is pointed at
                    if (held_bar == top->Name()) {
                        if (const auto bar = port::FindScrollbar(*top)) scroll_to(bar->RowAt(y - grab));
                        return;
                    }
                    release_bar();  // the screen has changed under the button
                }
                const bool on_board = (session.battle && dynamic_cast<cGameMenu*>(top)) ||
                                      (puzzle && dynamic_cast<cPuzzleMenu*>(top));
                if (click && on_board && tutorial.visible()) {  // as ✕: first it closes the hint
                    handle("a");
                    return;
                }
                if (auto* game = dynamic_cast<cGameMenu*>(top); game && session.battle && point_battle(*game, x, y, click)) {
                    return;
                }
                if (auto* solo = dynamic_cast<cPuzzleMenu*>(top); solo && puzzle && point_puzzle(*solo, x, y, click)) return;
                if (const auto* popup = dynamic_cast<const cCampaignPopupMenu*>(top)) {
                    // Port, at the user's request: the place menu closes when the pointer leaves it.
                    if (campaign.InPopup(graphics, *popup, x, y, 16)) {
                        entered_popup = popup;
                    } else if (entered_popup == popup) {
                        entered_popup = nullptr;
                        handle("b");
                        return;
                    }
                    if (campaign.PointPopup(graphics, *popup, x, y) && click) handle("a");
                    return;
                }
                entered_popup = nullptr;
                // On the map the circle is the pointer; a click is ✕ on what it is over: travel, or the place's menu.
                if (!session.battle && campaign.active() && !campaign.playing_scene() && top->Name() == "MapMenu") {
                    // The pointer stops at the edges of the screen, also with the mouse beyond them.
                    x = std::clamp(x, 0.0f, static_cast<float>(page_width - 1));
                    y = std::clamp(y, 0.0f, static_cast<float>(kHeight - 1));
                    pointer_x = x, pointer_y = y;
                    // Port, at the user's request: of the boxes only portrait, "+" and quests are clicked. In 16:9 the rest lets the map
                    // show and be clicked; in 4:3 they never fade, so what is under them is left alone.
                    const bool covered = ui_shift == 0 && (port::MapBox(false, false).Holds(x, y) ||
                                                           port::MapBox(true, false).Holds(x, y));
                    const Widget* widget = under(*top, x, y);
                    const bool portrait = port::MapPortrait(ui_shift > 0).Holds(x, y);
                    map_over_ui = covered || portrait || widget;
                    campaign.PointMap(x, y, map_over_ui);
                    const bool plain = widget && widget->kind == WidgetKind::Button;  // "+" and the quests
                    const std::string name = plain ? widget->name : std::string();
                    if (top->Focus() != name) {
                        stack.Run([&name](cSageMenu& menu) { menu.SetFocus(name); });
                    }
                    if (plain) {
                        // Pressed by name: ✕ on the map means the place under the circle.
                        if (click && !campaign.Busy()) {
                            stack.Press(name);
                            Track(stack, open);
                            serve();
                        }
                        return;
                    }
                    if (!widget) {
                        if (!click) return;
                        if (portrait) handle("left_bumper");  // the inventory, as L1
                        else if (!covered) handle("a");
                        return;
                    }
                }
                // Port, at the user's request: the inventory tabs are clicked, not only turned with L1/R1.
                if (click && dynamic_cast<cHeroDetailsMenu*>(top)) {
                    for (int tab = 0; tab <= static_cast<int>(HeroTab::Awards); ++tab) {
                        const Widget* icon = top->Layout().Find("icon_tab" + std::to_string(tab));
                        if (!icon || !port::WidgetArea(top->Layout(), *icon).Holds(x - ui_shift, y)) continue;
                        audio.Play("snd_buttdown");
                        audio.Play("snd_buttup");
                        stack.Run([tab](cSageMenu& menu) {
                            static_cast<cHeroDetailsMenu&>(menu).SelectTab(static_cast<HeroTab>(tab));
                        });
                        return;
                    }
                }
                if (click && press_scrollbar(*top, x, y)) return;
                const Widget* widget = under(*top, x, y);
                if (!widget) {
                    // A talk, the slides or a hint that does not block: a click anywhere goes on.
                    if (click && (dynamic_cast<cConversationMenu*>(top) || campaign.playing_scene() || tutorial.visible())) {
                        handle("a");
                    }
                    return;
                }
                // Copied: moving the focus may rewrite the screen.
                const WidgetKind kind = widget->kind;
                const std::string name = widget->name, button = widget->Attribute("gp_button"), graphic = widget->graphic;
                const bool own_button = kind == WidgetKind::GamepadButton || kind == WidgetKind::Icon ||
                                        kind == WidgetKind::GamepadDroplist || kind == WidgetKind::Editor;
                if (!own_button && !typing && top->Focus() != name) {
                    stack.Run([&name](cSageMenu& menu) {
                        menu.SetFocus(name);
                        menu.OnFocusMoved();
                    });
                }
                if (!click) return;
                if (kind == WidgetKind::Icon) {
                    std::string command = port::PadCommand(graphic);
                    // In the two-player screen the second box has its own keys for the hero.
                    if (name == "icon_prevhero2") command = "left";
                    if (name == "icon_nexthero2") command = "right";
                    handle(command);
                } else if (own_button && !button.empty()) {
                    handle(button);
                } else {
                    // [Verified in game by the user] the runes are chosen with square, not with cross.
                    handle(dynamic_cast<cSelectRuneMenu*>(top) ? "x" : "a");
                }
            };
            // The right button only goes back: it never opens the pause.
            const auto point_back = [&] {
                handle(!menu_open() && dynamic_cast<cPauseMenu*>(stack.Top()) ? "resume" : "b");
            };
            float wheel_turn = 0;  // not yet a whole row
            const auto scroll = [&](float turn) {
                if (turn == 0 || !stack.Top()) return;
                if (!menu_open() && !drop.widget.empty()) return;  // the drop-downs show all their entries
                // In a list the rows move and the focus stays under the pointer. Touchpads turn in fractions.
                wheel_turn += turn;
                for (; std::abs(wheel_turn) >= 1; wheel_turn -= std::copysign(1.0f, wheel_turn)) {
                    const int direction = wheel_turn > 0 ? -1 : 1;
                    if (menu_open()) {
                        (overlay.open() ? overlay : debug).Wheel(direction);
                        point(pointer_x, pointer_y, false);
                        continue;
                    }
                    stack.Run([&](cSageMenu& menu) {
                        if (port::ScrollList(menu, direction)) audio.Play("snd_buttup");
                    });
                    point(pointer_x, pointer_y, false);  // the row that has come under the pointer
                }
            };
            // The pointer is the game's arrow, as large as the window makes the rest.
            SDL_Cursor *arrow = nullptr, *crosshair = nullptr;
            bool aiming_shown = false;
            const auto make_cursor = [&](SDL_Cursor*& cursor, const char* name, int hot) {
                const auto path = data_folder / "png/Assets/Cursors" / name;
                SDL_Surface* image = SDL_LoadPNG(path.string().c_str());
                if (!image) return;
                int width = 0, height = 0;
                SDL_GetWindowSize(window, &width, &height);
                const float size = std::max(1.0f, static_cast<float>(height) / kHeight);
                SDL_Surface* scaled = SDL_ScaleSurface(image, static_cast<int>(image->w * size),
                                                       static_cast<int>(image->h * size), SDL_SCALEMODE_LINEAR);
                if (scaled) {
                    if (SDL_Cursor* made = SDL_CreateColorCursor(scaled, static_cast<int>(hot * size), static_cast<int>(hot * size))) {
                        SDL_DestroyCursor(cursor);
                        cursor = made;
                    }
                    SDL_DestroySurface(scaled);
                }
                SDL_DestroySurface(image);
            };
            const auto make_arrow = [&] {
                make_cursor(arrow, "CursorMain.png.png", 2);
                make_cursor(crosshair, "CursorSelect.png.png", 16);
                SDL_SetCursor(aiming_shown ? crosshair : arrow);
            };

            stack.Open(std::make_unique<cMainMenu>());
            Track(stack, open);
            if (!shot.empty()) {
                std::istringstream list(keys);
                // After every key we wait for the animations and the monster's turn; `wait` lets a second pass, `auto`
                // moves the hero with the suggested move (`auto*N` for N times).
                // In the minigames the cursor is taken to the suggested move and it is carried out.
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
                        // `tap:KEY:N`: the key, then only N fiftieths (to photograph an animation halfway).
                        const std::size_t colon = key.find(':', 4);
                        handle(key.substr(4, colon - 4));
                        if (colon == std::string::npos) return;
                        for (int i = std::atoi(key.c_str() + colon + 1); i > 0; --i) update(0.02);
                        return;
                    }
                    if (key.rfind("move:", 0) == 0) {
                        // The suggested move, photographed after N fiftieths without waiting for the end.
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
                    if (key.rfind("tap:", 0) == 0) {  // the key without waiting: to photograph the walk
                        handle(key.substr(4));
                        for (int i = 0; i < 25; ++i) update(0.02);
                        return;
                    }
                    if (key.rfind("steer:", 0) == 0) {
                        // `steer:X:Y:S`: the push (X, Y) held for S seconds, then released.
                        float x = 0, y = 0, seconds = 0;
                        if (std::sscanf(key.c_str() + 6, "%f:%f:%f", &x, &y, &seconds) == 3) {
                            campaign.Steer(x, y);
                            for (int i = static_cast<int>(seconds / 0.02f); i > 0; --i) update(0.02);
                            campaign.Steer(0, 0);
                        }
                        return;
                    }
                    if (key == "remaster") {  // waits for the end of the remastering
                        using State = port::Remaster::State;
                        while (remaster.state() == State::Running) {
                            SDL_Delay(50);
                            remaster.Poll();
                        }
                        return;
                    }
                    if (key.rfind("goto:", 0) == 0) {
                        campaign.Teleport(key.substr(5));
                        return;
                    }
                    if (key.rfind("spawn:", 0) == 0) {  // without waiting: the effect must be photographed at once
                        campaign.ToggleEncounter(key.substr(6));
                        for (int i = 0; i < 20; ++i) update(0.02);
                        return;
                    }
                    if (key.rfind("gold:", 0) == 0) {
                        // The current hero's gold; to be given before opening the screen that shows it.
                        for (SaveHero& hero : data->game.heroes) {
                            if (hero.name == data->game.last_hero) hero.gold = std::atoi(key.c_str() + 5);
                        }
                        return;
                    }
                    if (key.rfind("xp:", 0) == 0) {
                        campaign.SetExperience(std::atoi(key.c_str() + 3));
                        return;
                    }
                    if (key.rfind("intro:", 0) == 0) {  // the encounter photographed halfway through the crest
                        if (campaign.active()) campaign.Meet(key.substr(6), true);
                        for (int i = 0; i < 80; ++i) update(0.02);
                        return;
                    }
                    if (key.rfind("meet:", 0) == 0) {
                        if (campaign.active()) campaign.Meet(key.substr(5), true);
                        settle();
                        return;
                    }
                    if (key.rfind("hover:", 0) == 0 || key.rfind("click:", 0) == 0) {  // the mouse, in page points
                        const std::size_t colon = key.find(':', 6);
                        draw();
                        point(static_cast<float>(std::atoi(key.c_str() + 6)),
                              static_cast<float>(std::atoi(key.c_str() + colon + 1)), key[0] == 'c');
                        release_bar();
                        settle();
                        return;
                    }
                    if (key.rfind("drag:", 0) == 0) {  // `drag:X:Y:TO_X:TO_Y`: pressed, moved, released
                        float at[4] = {};
                        std::size_t from = 4;
                        for (float& value : at) {
                            value = static_cast<float>(std::atoi(key.c_str() + from + 1));
                            from = std::min(key.find(':', from + 1), key.size() - 1);
                        }
                        draw();
                        point(at[0], at[1], true);
                        point(at[2], at[3], false);
                        release_bar();
                        settle();
                        return;
                    }
                    if (key == "rclick" || key == "wheelup" || key == "wheeldown") {
                        if (key == "rclick") point_back();
                        else scroll(key == "wheelup" ? 1.0f : -1.0f);
                        settle();
                        return;
                    }
                    if (key == "splash") {  // the title screen, after the movies
                        open_splash();
                        return;
                    }
                    if (key.rfind("scene:", 0) == 0) {
                        campaign.PlayScene("Assets/CutScenes/" + key.substr(6) + ".xml");
                        return;
                    }
                    if (key.rfind("capture:", 0) == 0) {  // the capture trial, without the battle that precedes it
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
                        // The effect starts on the board and on the enemy portrait; the photo arrives after three
                        // tenths.
                        if (session.battle) {
                            session.battle->ShowEffect(key.substr(3), 512, 396);
                            session.battle->ShowEffect(key.substr(3), 790, 131);
                            for (int i = 0; i < 15; ++i) update(0.02);
                        }
                        return;
                    }
                    if (key.rfind("p1:", 0) == 0 || key.rfind("p2:", 0) == 0) {  // the key from a pad
                        virtual_pads = true;
                        input_pad = key[1] - '1';
                        handle(key.substr(3));
                        input_pad = -1;
                        settle();
                        return;
                    }
                    handle(key == "esc" ? escape_key() : key);  // `esc`: the keyboard's, not the pad's triangle
                    settle();
                };
                const auto snapshot = [&](int wait_ms) {
                // Two frames, to see the fades finished.
                draw();
                SDL_Delay(wait_ms);
                draw();
                const SDL_Rect used{0, 0, static_cast<int>(page_width * scale), static_cast<int>(kHeight * scale)};
                SDL_SetRenderScale(renderer, 1, 1);  // the reading is in page points
                SDL_Surface* pixels = SDL_RenderReadPixels(renderer, &used);
                if (!pixels || !SDL_SavePNG(pixels, shot.c_str())) {
                    SDL_Log("image not saved: %s", SDL_GetError());
                    result = 1;
                }
                SDL_DestroySurface(pixels);
                };
                if (keys != "-") {
                    for (std::string key; std::getline(list, key, ',');) run_key(key);
                    snapshot(1600);
                } else {
                    // To play from the command line: every line is a list of keys; after each the screen is saved and
                    // the menu on top is written. `quit` closes.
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
            // At startup the movies, then the title; with --shot only on request (`splash` key).
            port::Movies movies;
            if (shot.empty()) {
                open_splash();
                if (intro_movies) movies.Start(data_folder);
            }
            Uint64 last = SDL_GetTicksNS();
            // [Read] 0x001ea280: a held direction (d-pad or stick) repeats every 300 ms.
            constexpr Uint64 kRepeat = 300;
            static const char* const kDirections[4] = {"up", "down", "left", "right"};
            Uint64 repeat_at[4] = {};
            bool was_held[4] = {};
            std::vector<std::array<bool, 2>> trigger_held;  // L2 and R2 of every pad, on the previous round
            const auto pressed = [&](const std::string& key) {
                for (int d = 0; d < 4; ++d) {
                    if (key != kDirections[d]) continue;
                    was_held[d] = true;
                    repeat_at[d] = SDL_GetTicks() + kRepeat;
                }
                handle(key);
            };
            // Port addition: Alt+Enter switches from window to full screen (the desktop one, with black bands) and
            // back. The key does not reach the game.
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
            // The pads already connected to the first-run window are not announced again.
            if (int count = 0; SDL_JoystickID* ids = SDL_GetGamepads(&count)) {
                for (int i = 0; i < count; ++i) add_pad(ids[i]);
                SDL_free(ids);
            }
            // Port addition: the symbols on screen are those of the device used last; at the start the pad's, if one
            // is connected.
            device.set_keyboard(std::ranges::none_of(pads, [](const SDL_Gamepad* pad) { return pad != nullptr; }));
            make_arrow();
            SDL_HideCursor();  // until the mouse moves
            bool mouse_in_use = false, pointer_shown = false;
            // Width of the picture on screen, in game points: the stretched 4:3 page covers the 16:9 one.
            const auto shown_width = [&](int width) {
                return stretched() ? static_cast<int>(port::wide::kWidth) : width;
            };
            // The mouse in page points.
            const auto from_window = [&](float window_x, float window_y, float& x, float& y) {
                SDL_RenderCoordinatesFromWindow(renderer, window_x, window_y, &x, &y);
                if (stretched()) x *= static_cast<float>(page_width) / port::wide::kWidth;
            };
            while (running) {
                if (movies.active()) {
                    for (SDL_Event event; SDL_PollEvent(&event);) {
                        device.See(event);
                        if (switched(event)) continue;
                        if (event.type == SDL_EVENT_QUIT) running = false;
                        if (event.type == SDL_EVENT_GAMEPAD_ADDED) add_pad(event.gdevice.which);
                        if ((event.type == SDL_EVENT_KEY_DOWN && !event.key.repeat) ||
                            event.type == SDL_EVENT_GAMEPAD_BUTTON_DOWN || event.type == SDL_EVENT_MOUSE_BUTTON_DOWN) {
                            movies.Skip();
                        }
                    }
                    SDL_SetRenderTarget(renderer, nullptr);
                    SDL_SetRenderDrawColor(renderer, 0, 0, 0, 255);
                    SDL_RenderClear(renderer);
                    SDL_SetRenderLogicalPresentation(renderer, shown_width(kWidth), kHeight,
                                                     SDL_LOGICAL_PRESENTATION_LETTERBOX);
                    movies.Draw(renderer, static_cast<float>(shown_width(kWidth)), kHeight);
                    SDL_RenderPresent(renderer);
                    SDL_Delay(5);
                    last = SDL_GetTicksNS();
                    continue;
                }
                const SDL_FPoint push = HeldDirection(pads, bindings);
                // With the F1 menu open the game stands still (the music goes on).
                campaign.Steer(menu_open() ? 0 : push.x, menu_open() ? 0 : push.y);
                const Uint64 now = SDL_GetTicksNS();
                const double elapsed = static_cast<double>(now - last) / 1e9;
                double step = elapsed;
                // The screen shows frames at a steady pace, but the loop wakes up a bit early or late: with vertical
                // sync the game time goes in whole periods of the screen, or the map scrolls in jerks.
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
                    device.See(event);
                    if (switched(event)) continue;
                    if (event.type == SDL_EVENT_QUIT) running = false;
                    // The pointer is there while the mouse is the thing in use.
                    if (event.type == SDL_EVENT_KEY_DOWN || event.type == SDL_EVENT_GAMEPAD_BUTTON_DOWN ||
                        !device.keyboard()) {
                        mouse_in_use = false;
                        campaign.ReleaseMap();
                    }
                    if (event.type == SDL_EVENT_MOUSE_MOTION || event.type == SDL_EVENT_MOUSE_BUTTON_DOWN) {
                        if (device.keyboard()) mouse_in_use = true;
                    }
                    if (event.type == SDL_EVENT_WINDOW_FOCUS_LOST) campaign.ReleaseMap();
                    if (event.type == SDL_EVENT_WINDOW_PIXEL_SIZE_CHANGED) make_arrow();
                    if (event.type == SDL_EVENT_MOUSE_MOTION || event.type == SDL_EVENT_MOUSE_BUTTON_DOWN) {
                        const bool moved = event.type == SDL_EVENT_MOUSE_MOTION;
                        float x = 0, y = 0;
                        from_window(moved ? event.motion.x : event.button.x, moved ? event.motion.y : event.button.y, x,
                                    y);
                        if (moved) {
                            if (!(event.motion.state & SDL_BUTTON_LMASK)) release_bar();  // let go out of sight
                            if (device.keyboard()) point(x, y, false);
                        } else if (event.button.button == SDL_BUTTON_LEFT) {
                            point(x, y, true);
                        } else if (event.button.button == SDL_BUTTON_RIGHT) {
                            point_back();
                        }
                        continue;
                    }
                    if (event.type == SDL_EVENT_MOUSE_BUTTON_UP) {
                        if (event.button.button == SDL_BUTTON_LEFT) release_bar();
                        continue;
                    }
                    if (event.type == SDL_EVENT_MOUSE_WHEEL) {
                        scroll(event.wheel.y);
                        continue;
                    }
                    if (event.type == SDL_EVENT_KEY_DOWN && event.key.key == SDLK_F1) {
                        if (!event.key.repeat) handle("f1");
                        continue;
                    }
                    if (event.type == SDL_EVENT_KEY_DOWN && !overlay.capturing() &&
                        (event.key.key == SDLK_F12 || (event.key.key == SDLK_B && (event.key.mod & SDL_KMOD_CTRL)))) {
                        if (!event.key.repeat) handle(event.key.key == SDLK_F12 ? "f12" : "backdrops");
                        continue;
                    }
                    // The F1 menu is assigning a key: it is this one.
                    if (event.type == SDL_EVENT_KEY_DOWN && overlay.capturing()) {
                        if (event.key.key == SDLK_ESCAPE) {
                            if (!event.key.repeat) handle("f1");  // cancels the wait
                        } else if (!event.key.repeat && !port::KeyBindings::Reserved(event.key.key)) {
                            overlay.Captured(event.key.key);
                            // Still pressed: it must not count at once as a direction.
                            for (int d = 0; d < 4; ++d) was_held[d] = true, repeat_at[d] = SDL_GetTicks() + kRepeat;
                        }
                        continue;
                    }
                    if (typing && !menu_open() && (event.type == SDL_EVENT_TEXT_INPUT || event.type == SDL_EVENT_KEY_DOWN)) {
                        if (event.type == SDL_EVENT_TEXT_INPUT) {
                            // Latin-1 only, like the game's fonts.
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
                        if (event.key.key == SDLK_ESCAPE) {
                            if (event.key.repeat) continue;  // held down it would open and close the pause
                            key = escape_key();
                        }
                        // Runes are chosen only with square, where cross does nothing: there the cross button counts
                        // too.
                        if (event.key.key == bindings.Key(4) && !menu_open() &&
                            dynamic_cast<cSelectRuneMenu*>(stack.Top())) {
                            key = "x";
                        }
                        // The program repeats the directions, at the game's pace.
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
                        if (std::ranges::none_of(pads, [](const SDL_Gamepad* pad) { return pad != nullptr; })) {
                            device.set_keyboard(true);
                        }
                    }
                    // Port: the two sticks pressed together open and close the options, like F1.
                    if (event.type == SDL_EVENT_GAMEPAD_BUTTON_DOWN &&
                        (event.gbutton.button == SDL_GAMEPAD_BUTTON_LEFT_STICK ||
                         event.gbutton.button == SDL_GAMEPAD_BUTTON_RIGHT_STICK)) {
                        SDL_Gamepad* pad = SDL_GetGamepadFromID(event.gbutton.which);
                        const auto other = event.gbutton.button == SDL_GAMEPAD_BUTTON_LEFT_STICK
                                               ? SDL_GAMEPAD_BUTTON_RIGHT_STICK
                                               : SDL_GAMEPAD_BUTTON_LEFT_STICK;
                        if (pad && SDL_GetGamepadButton(pad, other)) handle("f1");
                        continue;
                    }
                    if (event.type == SDL_EVENT_GAMEPAD_BUTTON_DOWN) {
                        const auto found = std::ranges::find(pads, SDL_GetGamepadFromID(event.gbutton.which));
                        input_pad = found == pads.end() ? -1 : static_cast<int>(found - pads.begin());
                        pressed(ButtonName(static_cast<SDL_GamepadButton>(event.gbutton.button)));
                        input_pad = -1;
                    }
                }
                // The triggers are axes: they count as a button when they pass a quarter of the travel.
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
                        // The stick counts beyond a quarter of the travel, as in the game.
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
                // The hero is changed with L1 and R1 without asking to save the settings: it is written here.
                if (written_hero != data->game.last_hero) {
                    written_hero = data->game.last_hero;
                    save_settings();
                }
                draw();
                SDL_SetRenderTarget(renderer, nullptr);
                SDL_SetRenderDrawColor(renderer, 0, 0, 0, 255);
                SDL_RenderClear(renderer);
                SDL_SetRenderLogicalPresentation(renderer, shown_width(page_width), kHeight, SDL_LOGICAL_PRESENTATION_LETTERBOX);
                // Whole pixels only: a row or column the page covers in part is never drawn over, and would still show
                // what was there before (the map under the Citadel). The margin forgives the rounding of the scale.
                const SDL_FRect used{0, 0, std::floor(static_cast<float>(page_width) * scale + 0.01f),
                                     std::floor(kHeight * scale + 0.01f)};
                SDL_RenderTexture(renderer, page, &used, nullptr);
                if (menu_open()) campaign.ReleaseMap();  // no scrolling below the F1 menu
                // On the map the circle of the game takes the place of the arrow.
                const bool circle = !session.battle && campaign.active() && !campaign.playing_scene() && stack.Top() &&
                                    stack.Top()->Name() == "MapMenu" && !overlay.open() && !debug.open();
                // Beyond the window no motion arrives: on the map the mouse is read, so that the scrolling goes on.
                const bool place_menu = dynamic_cast<const cCampaignPopupMenu*>(stack.Top()) != nullptr;
                if (mouse_in_use && (circle || place_menu) && (SDL_GetWindowFlags(window) & SDL_WINDOW_INPUT_FOCUS)) {
                    float mouse_x = 0, mouse_y = 0;
                    int left = 0, top = 0, width = 0, height = 0;
                    SDL_GetGlobalMouseState(&mouse_x, &mouse_y);
                    SDL_GetWindowPosition(window, &left, &top);
                    SDL_GetWindowSize(window, &width, &height);
                    mouse_x -= static_cast<float>(left), mouse_y -= static_cast<float>(top);
                    if (mouse_x < 0 || mouse_y < 0 || mouse_x >= static_cast<float>(width) ||
                        mouse_y >= static_cast<float>(height)) {
                        float x = 0, y = 0;
                        from_window(mouse_x, mouse_y, x, y);
                        point(x, y, false);
                    }
                }
                if (const bool shown = mouse_in_use && (!circle || map_over_ui); shown != pointer_shown) {
                    pointer_shown = shown;
                    if (shown) SDL_ShowCursor();
                    else SDL_HideCursor();
                }
                // The crosshair while a target is chosen.
                const auto* fighting = session.battle ? dynamic_cast<cGameMenu*>(stack.Top()) : nullptr;
                if (const bool aiming = fighting && fighting->mode() == cGameMenu::Mode::Target; aiming != aiming_shown) {
                    aiming_shown = aiming;
                    SDL_SetCursor(aiming ? crosshair : arrow);
                }
                SDL_RenderPresent(renderer);
                if (!vsync) SDL_Delay(4);  // without sync the loop must not spin idle
            }
        }
    }
    SDL_DestroyTexture(page);
    SDL_DestroyRenderer(renderer);
    SDL_DestroyWindow(window);
    SDL_Quit();
    return result;
}
// An error nobody handled: it ends up in the log, and the player is told where to look.
catch (const std::exception& problem) {
    SDL_Log("uncaught exception: %s", problem.what());
    SDL_ShowSimpleMessageBox(SDL_MESSAGEBOX_ERROR, "Wargstone", problem.what(), nullptr);
    return 1;
}
