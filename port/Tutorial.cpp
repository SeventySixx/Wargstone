#include "Tutorial.hpp"

#include <SDL3/SDL.h>

#include <algorithm>
#include <cstdlib>
#include <fstream>

#include "BinaryXml.hpp"

extern "C" {
#include "lauxlib.h"
#include "lua.h"
#include "lualib.h"
}

namespace wargstone::port {
namespace {

int False(lua_State* L) {
    lua_pushboolean(L, 0);
    return 1;
}
int True(lua_State* L) {
    lua_pushboolean(L, 1);
    return 1;
}
int Nothing(lua_State*) { return 0; }
int Platform(lua_State* L) {
    lua_pushnumber(L, 5);  // PLATFORM_PS2
    return 1;
}

Tutorial& Self(lua_State* L) {
    lua_pushstring(L, "tutorial");
    lua_rawget(L, LUA_REGISTRYINDEX);
    auto* self = static_cast<Tutorial*>(lua_touserdata(L, -1));
    lua_pop(L, 1);
    return *self;
}

void Collect(const XmlElement& element, std::vector<const XmlElement*>& found) {
    if (element.name == "Tutorial") found.push_back(&element);
    for (const auto& child : element.children) Collect(child, found);
}

}  // namespace

Tutorial::Tutorial(const std::filesystem::path& data, const MenuGame& game) : game_(game), state_(lua_open()) {
    luaopen_base(state_);
    luaopen_string(state_);
    luaopen_table(state_);
    lua_settop(state_, 0);
    lua_pushstring(state_, "tutorial");
    lua_pushlightuserdata(state_, this);
    lua_rawset(state_, LUA_REGISTRYINDEX);
    const std::pair<const char*, lua_CFunction> functions[] = {
        {"TUTORIAL_OPEN", Open},          {"TUTORIAL_CLOSE", Close},         {"TUTORIAL_GET_INV_MODE", InventoryTab},
        {"TUTORIAL_GET_HERO", HeroIndex}, {"TUTORIAL_GLOW_WIDGET", Nothing}, {"SET_GAMEPAD_OBJECT", Nothing},
        {"IS_GAMEPAD_MODE", True},        {"GET_PLATFORM", Platform},        {"QUEST_IS_ACTIVE", False},
        {"QUEST_COMPLETE", Nothing},      {"QUEST_COUNT_DONE", Nothing},     {"QUEST_GET_CURRENT_LOCATION", Nothing},
    };
    for (const auto& [name, function] : functions) lua_register(state_, name, function);
    lua_pushnumber(state_, 5);
    lua_setglobal(state_, "PLATFORM_PS2");
    lua_pushnumber(state_, 1);
    lua_setglobal(state_, "PLATFORM_XBOX360");
    lua_pushnumber(state_, 4);
    lua_setglobal(state_, "PLATFORM_WII");

    const std::string script = (data / "lua_src/Assets/Tutorials/Tutorials.lua").string();
    if (luaL_loadfile(state_, script.c_str()) != 0 || lua_pcall(state_, 0, 0, 0) != 0) {
        SDL_Log("suggerimenti: %s", lua_tostring(state_, -1));
        lua_settop(state_, 0);
        return;
    }
    const auto document = LoadBinaryXml((data / "pak/Assets/Tutorials/Tutorials.xml").string());
    if (!document) return;
    std::vector<const XmlElement*> nodes;
    Collect(*document, nodes);
    for (const XmlElement* node : nodes) {
        if (node->Attribute("name").empty()) continue;
        Definition definition;
        definition.name = node->Attribute("name");
        definition.heading = node->Attribute("heading");
        definition.text = node->Attribute("description_gamepad");
        if (definition.text.empty()) definition.text = node->Attribute("description");
        definition.handler = node->Attribute("event");
        definition.per_hero = node->Attribute("type") == "hero";
        definition.modal = node->Attribute("modal") == "yes";
        definition.appearances = std::max(1, std::atoi(node->Attribute("appearances").c_str()));
        if (!definition.handler.empty() &&
            std::find(handlers_.begin(), handlers_.end(), definition.handler) == handlers_.end()) {
            handlers_.push_back(definition.handler);
        }
        definitions_.push_back(std::move(definition));
    }
}

Tutorial::~Tutorial() { lua_close(state_); }

void Tutorial::SetRecord(const std::filesystem::path& file) {
    record_ = file;
    std::ifstream in(file);
    for (std::string line; std::getline(in, line);) {
        const std::size_t tab = line.find('\t');
        if (tab != std::string::npos) seen_[line.substr(0, tab)] = std::atoi(line.c_str() + tab + 1);
    }
}

void Tutorial::SetContext(const std::string& hero, int inventory_tab) {
    hero_ = hero;
    inventory_tab_ = inventory_tab;
}

const Tutorial::Definition* Tutorial::Find(const std::string& name) const {
    for (const Definition& definition : definitions_) {
        if (definition.name == name) return &definition;
    }
    return nullptr;
}

void Tutorial::Show(const std::string& name) {
    const Definition* definition = Find(name);
    if (!definition || !game_.tutorials) return;
    const std::string key = definition->per_hero ? name + "@" + hero_ : name;
    if (seen_[key] >= definition->appearances) return;
    ++seen_[key];
    current_ = name;
    SDL_LogDebug(SDL_LOG_CATEGORY_APPLICATION, "suggerimento %s", name.c_str());
    if (record_.empty()) return;
    std::error_code error;
    std::filesystem::create_directories(record_.parent_path(), error);
    std::ofstream out(record_);
    for (const auto& [entry, count] : seen_) out << entry << '\t' << count << '\n';
}

int Tutorial::Open(lua_State* L) {
    if (lua_isstring(L, 1)) Self(L).Show(lua_tostring(L, 1));
    return 0;
}

int Tutorial::Close(lua_State* L) {
    Self(L).current_.clear();
    return 0;
}

int Tutorial::InventoryTab(lua_State* L) {
    lua_pushnumber(L, static_cast<lua_Number>(Self(L).inventory_tab_));
    return 1;
}

int Tutorial::HeroIndex(lua_State* L) {
    lua_pushnumber(L, Self(L).game_.heroes.empty() ? -1.0f : 0.0f);
    return 1;
}

void Tutorial::Event(const std::string& code, const std::string& name, const std::string& detail) {
    for (const std::string& handler : handlers_) {
        lua_getglobal(state_, "Tutorial");
        if (!lua_istable(state_, -1)) {
            lua_settop(state_, 0);
            return;
        }
        lua_pushstring(state_, handler.c_str());
        lua_gettable(state_, -2);
        if (lua_isfunction(state_, -1)) {
            lua_pushstring(state_, code.c_str());
            lua_pushstring(state_, name.c_str());
            lua_pushstring(state_, detail.c_str());
            lua_pushnumber(state_, 0);
            lua_pushnumber(state_, 0);
            if (lua_pcall(state_, 5, 0, 0) != 0) SDL_Log("suggerimenti: %s", lua_tostring(state_, -1));
        }
        lua_settop(state_, 0);
    }
    // Un suggerimento appena apparso lo sa (MainMenu2 lo aspetta).
    if (current_ != displayed_) {
        displayed_ = current_;
        if (!current_.empty()) Event("OnDisplayed", current_);
    }
}

bool Tutorial::modal() const {
    const Definition* definition = Find(current_);
    return definition && definition->modal;
}

void Tutorial::Click() {
    const std::string closing = current_;
    Event("OnClickToContinue", closing);
    if (current_ == closing) current_.clear();  // nessun gestore l'ha chiuso
}

// [Letto] 0x001df9a8 (img_tutorial), fase 2 [Verificata] in gioco: da InteractiveTutorial.png il riquadro
// (0,246,512x186) e la consigliera (0,0,332x245); titolo a (350,492), righe ogni 20 da (366,530), «Continua» in basso.
void Tutorial::Draw(Graphics& graphics) const {
    const Definition* definition = Find(current_);
    if (!definition) return;
    const std::string sheet = "Assets/Graphics/InteractiveTutorial.png";
    graphics.Sheet(sheet, {0, 246, 512, 186}, {240, 492, 768, 279});
    graphics.Sheet(sheet, {0, 0, 332, 245}, {-20, 463, 412, 304});
    graphics.Text("font_button", game_.Text(definition->heading), 350, 492, kTextLeft);
    graphics.Draw(DrawText{"font_system", game_.Text(definition->text), 366, 530, 630, 150, kTextLeft});
    if (!definition->modal) return;
    const std::string next = game_.Text("[PRESSCONT]");
    graphics.Text("font_small", next, 1000, 683, kTextRight);
    graphics.Draw(DrawImage{"img_gamepad_a", 972 - graphics.Width("font_small", next), 681, 24, 24});
}

}  // namespace wargstone::port
