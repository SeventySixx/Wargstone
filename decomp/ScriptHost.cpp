#include "ScriptHost.hpp"

#include <algorithm>
#include <fstream>
#include <iterator>

extern "C" {
#include <lauxlib.h>
#include <lua.h>
#include <lualib.h>
}

namespace wargstone {
namespace {

static_assert(sizeof(lua_Number) == sizeof(float), "il gioco usa numeri a precisione singola");

constexpr HookKind kKinds[] = {HookKind::QuerySkill,  HookKind::ReceiveDamage, HookKind::GiveDamage,
                               HookKind::ReceiveMana, HookKind::ReceiveXp,     HookKind::ReceiveGold};

const char* HookName(HookKind kind) {
    switch (kind) {
        case HookKind::QuerySkill: return "OnQuerySkill";
        case HookKind::ReceiveDamage: return "OnReceiveDamage";
        case HookKind::GiveDamage: return "OnGiveDamage";
        case HookKind::ReceiveMana: return "OnReceiveMana";
        case HookKind::ReceiveXp: return "OnReceiveXP";
        case HookKind::ReceiveGold: return "OnReceiveGold";
    }
    return "";
}

ScriptHost& Host(lua_State* L) {
    return *static_cast<ScriptHost*>(lua_touserdata(L, lua_upvalueindex(1)));
}

Combatant& Argument(lua_State* L) {
    Combatant* combatant = Host(L).Find(static_cast<int>(luaL_checknumber(L, 1)));
    if (!combatant) luaL_error(L, "personaggio non disponibile");
    return *combatant;
}

int Element(lua_State* L) { return static_cast<int>(lua_tonumber(L, lua_upvalueindex(2))); }

// [Letta] 0x001bce78 e simili: passa da OnReceiveMana, poi limita al massimo.
int AddMana(lua_State* L) {
    GiveMana(Argument(L), Element(L), static_cast<int>(luaL_checknumber(L, 2)));
    return 0;
}

// [Letta] 0x001c2998 e simili: nessun modificatore, non sotto zero.
int SubtractMana(lua_State* L) {
    int& mana = Argument(L).mana[Element(L)];
    mana = std::max(mana - static_cast<int>(luaL_checknumber(L, 2)), 0);
    return 0;
}

int GetMana(lua_State* L) {
    lua_pushnumber(L, static_cast<lua_Number>(Argument(L).mana[Element(L)]));
    return 1;
}

int GetLife(lua_State* L) {
    lua_pushnumber(L, static_cast<lua_Number>(Argument(L).life));
    return 1;
}

int PercentileChance(lua_State* L) {
    lua_pushnumber(L, static_cast<lua_Number>(Host(L).sync_dice().Roll(1, 100)));
    return 1;
}

// Solo interfaccia nel gioco.
int Ignore(lua_State*) { return 0; }

void Register(lua_State* L, ScriptHost* host, const std::string& name, lua_CFunction function, int element) {
    lua_pushstring(L, name.c_str());
    lua_pushlightuserdata(L, host);
    lua_pushnumber(L, static_cast<lua_Number>(element));
    lua_pushcclosure(L, function, 2);
    lua_settable(L, LUA_GLOBALSINDEX);
}

}  // namespace

ScriptHost::ScriptHost(cDice& sync_dice) : state_(lua_open()), sync_dice_(sync_dice) {
    // Niente librerie di file o di sistema.
    luaopen_base(state_);
    luaopen_table(state_);
    luaopen_string(state_);
    luaopen_math(state_);
    lua_settop(state_, 0);
    const char* elements[] = {"EARTH", "FIRE", "AIR", "WATER"};
    for (int element = 0; element < 4; ++element) {
        const std::string suffix = elements[element];
        Register(state_, this, "ADD_MANA_" + suffix, AddMana, element);
        Register(state_, this, "SUBTRACT_MANA_" + suffix, SubtractMana, element);
        Register(state_, this, "GET_MANA_" + suffix, GetMana, element);
    }
    Register(state_, this, "GET_LIFE", GetLife, 0);
    Register(state_, this, "PERCENTILE_CHANCE_SYNC", PercentileChance, 0);
    Register(state_, this, "NOTIFY_OF_ACTIVATED_ITEM", Ignore, 0);
}

ScriptHost::~ScriptHost() { lua_close(state_); }

Combatant* ScriptHost::Find(int index) const {
    const auto found = combatants_.find(index);
    return found == combatants_.end() ? nullptr : found->second;
}

bool ScriptHost::Load(const std::string& code, const std::string& source) {
    if (luaL_loadbuffer(state_, source.data(), source.size(), code.c_str()) != 0 ||
        lua_pcall(state_, 0, 0, 0) != 0) {
        errors_.emplace_back(lua_tostring(state_, -1));
        lua_settop(state_, 0);
        return false;
    }
    return true;
}

bool ScriptHost::LoadFile(const std::string& code, const std::string& path) {
    std::ifstream in(path, std::ios::binary);
    if (!in) {
        errors_.push_back("file non leggibile: " + path);
        return false;
    }
    return Load(code, std::string(std::istreambuf_iterator<char>(in), {}));
}

std::vector<Hook> ScriptHost::Hooks(const std::string& code) {
    std::vector<Hook> hooks;
    for (const HookKind kind : kKinds) {
        lua_pushstring(state_, code.c_str());
        lua_gettable(state_, LUA_GLOBALSINDEX);
        if (lua_istable(state_, -1)) {
            lua_pushstring(state_, HookName(kind));
            lua_gettable(state_, -2);
            if (lua_isfunction(state_, -1)) {
                hooks.push_back({kind, [this, code, kind](int value, int element, Combatant& owner,
                                                          Combatant& other) {
                                     return Call(code, kind, value, element, owner, other);
                                 }});
            }
        }
        lua_settop(state_, 0);
    }
    return hooks;
}

int ScriptHost::Call(const std::string& code, HookKind kind, int value, int element, Combatant& owner,
                     Combatant& other) {
    const auto previous = combatants_;
    combatants_[owner.index] = &owner;
    combatants_[other.index] = &other;
    const int top = lua_gettop(state_);

    lua_pushstring(state_, code.c_str());
    lua_gettable(state_, LUA_GLOBALSINDEX);
    lua_pushstring(state_, HookName(kind));
    lua_gettable(state_, -2);

    int arguments = 0;
    const auto push = [&](int number) {
        lua_pushnumber(state_, static_cast<lua_Number>(number));
        ++arguments;
    };
    push(value);
    if (kind == HookKind::ReceiveDamage) {  // (danno, attaccante, bersaglio)
        push(other.index);
        push(owner.index);
    } else if (kind == HookKind::GiveDamage) {
        push(owner.index);
        push(other.index);
    } else {
        push(owner.index);
        if (kind == HookKind::QuerySkill || kind == HookKind::ReceiveMana) push(element);
    }

    int result = value;
    if (lua_pcall(state_, arguments, 1, 0) != 0) {
        errors_.emplace_back(lua_tostring(state_, -1));  // il valore resta invariato
    } else {
        // [Letta] per l'oro: troncato a intero; un risultato non numerico vale 0.
        result = lua_isnumber(state_, -1) ? static_cast<int>(lua_tonumber(state_, -1)) : 0;
    }
    lua_settop(state_, top);
    combatants_ = previous;
    return result;
}

}  // namespace wargstone
