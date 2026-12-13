// I suggerimenti del gioco: le definizioni di `Assets/Tutorials/Tutorials.xml` e gli eventi di `Tutorials.lua`.
// [Ipotesi] l'evento è passato a tutti i gestori (ognuno controlla il nome che riceve); il riquadro è il nostro
// adattamento di cTutorialMenu (0x001df558), non ricostruito.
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

    // Quante volte è apparso ogni suggerimento: si legge e si scrive qui; vuoto = solo in memoria.
    void SetRecord(const std::filesystem::path& file);
    // Il nome dell'eroe (i suggerimenti «hero» si contano per eroe) e la pagina dell'inventario.
    void SetContext(const std::string& hero, int inventory_tab);
    void Event(const std::string& code, const std::string& name, const std::string& detail = "");

    bool visible() const { return !current_.empty(); }
    bool modal() const;  // prende i tasti finché non si preme A
    void Click();        // A
    bool Open(const std::string& name);  // chiesto da uno script di missione; falso se non compare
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
