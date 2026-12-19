// The game's hints: the definitions of `Assets/Tutorials/Tutorials.xml` and the events of `Tutorials.lua`. [Hypothesis]
// the event is passed to all handlers (each checks the name it receives); the box is our adaptation of cTutorialMenu
// (0x001df558), not reconstructed.
#pragma once

#include <filesystem>
#include <functional>
#include <map>
#include <string>
#include <vector>

#include "Graphics.hpp"
#include "menus/cSageMenu.hpp"

struct lua_State;

namespace wargstone::port {

class Tutorial {
public:
    Tutorial(const std::filesystem::path& data, const MenuGame& game);
    ~Tutorial();
    Tutorial(const Tutorial&) = delete;
    Tutorial& operator=(const Tutorial&) = delete;

    // How many times each hint appeared: read and written here; empty = only in memory.
    void SetRecord(const std::filesystem::path& file);
    // The hero's name (the "hero" hints are counted per hero) and the inventory page.
    void SetContext(const std::string& hero, int inventory_tab);
    void Event(const std::string& code, const std::string& name, const std::string& detail = "");

    bool visible() const { return !current_.empty(); }
    bool modal() const;  // takes the keys until A is pressed
    void Click();        // A
    bool Open(const std::string& name);  // requested by a quest script; false if it does not appear
    const std::string& current() const { return current_; }
    void SetCompleter(std::function<void(const std::string&)> complete) { complete_ = std::move(complete); }
    void Draw(Graphics& graphics) const;

private:
    struct Definition {
        std::string name, heading, text, handler;
        bool per_hero = false, modal = false;
        int appearances = 1;
    };
    static int OpenFromLua(lua_State* L);
    static int Complete(lua_State* L);
    static int QuestCount(lua_State* L);
    static int QuestActive(lua_State* L);
    static int Location(lua_State* L);
    static int Close(lua_State* L);
    static int InventoryTab(lua_State* L);
    static int HeroIndex(lua_State* L);
    const Definition* Find(const std::string& name) const;
    bool Show(const std::string& name);
    std::function<void(const std::string&)> complete_;

    const MenuGame& game_;
    lua_State* state_;
    std::vector<Definition> definitions_;
    std::vector<std::string> handlers_;
    std::map<std::string, int> seen_;
    std::filesystem::path record_;
    std::string current_, hero_, displayed_;
    int inventory_tab_ = 0;
};

}  // namespace wargstone::port
