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

int Number(lua_State* L, int position) { return static_cast<int>(luaL_checknumber(L, position)); }

void Push(lua_State* L, int value) { lua_pushnumber(L, static_cast<lua_Number>(value)); }

Combatant& Argument(lua_State* L, int position = 1) {
    Combatant* combatant = Host(L).Find(Number(L, position));
    if (!combatant) luaL_error(L, "personaggio non disponibile");
    return *combatant;
}

int Element(lua_State* L) { return static_cast<int>(lua_tonumber(L, lua_upvalueindex(2))); }

Battle& CurrentBattle(lua_State* L) {
    Battle* battle = Host(L).battle();
    if (!battle) luaL_error(L, "nessuna battaglia");
    return *battle;
}

// Coordinate degli script: x 1-8, y com'è. A differenza dell'originale si controllano i limiti.
std::pair<int, int> Cell(lua_State* L) {
    const int x = Number(L, 1) - 1, y = Number(L, 2);
    if (x < 0 || x >= cGridManager::kWidth || y < 0 || y >= cGridManager::kRows) luaL_error(L, "cella fuori limite");
    return {x, y};
}

constexpr int kCap = 99999;

// [Letta] 0x001bce78 e simili: passa da OnReceiveMana, poi limita al massimo.
int AddMana(lua_State* L) {
    GiveMana(Argument(L), Element(L), Number(L, 2));
    return 0;
}

// [Letta] 0x001c2998 e simili: nessun modificatore, non sotto zero.
int SubtractMana(lua_State* L) {
    int& mana = Argument(L).mana[Element(L)];
    mana = std::max(mana - Number(L, 2), 0);
    return 0;
}

// [Letta] 0x001c1cc0: limite al massimo soltanto.
int SetMana(lua_State* L) {
    Combatant& combatant = Argument(L);
    combatant.mana[Element(L)] = std::min(Number(L, 2), combatant.max_mana[Element(L)]);
    return 0;
}

int GetMana(lua_State* L) { Push(L, Argument(L).mana[Element(L)]); return 1; }
int GetMaxMana(lua_State* L) { Push(L, Argument(L).max_mana[Element(L)]); return 1; }
int GetLife(lua_State* L) { Push(L, Argument(L).life); return 1; }
int GetMaxLife(lua_State* L) { Push(L, Argument(L).max_life); return 1; }
int GetLevel(lua_State* L) { Push(L, Argument(L).level); return 1; }
int GetSkill(lua_State* L) {
    const int index = Number(L, 2);
    if (index < 0 || index > 6) luaL_error(L, "abilità inesistente");
    Push(L, Skill(Argument(L), index));
    return 1;
}

// [Letta] 0x001bc968: nessun modificatore.
int AddLife(lua_State* L) {
    Combatant& combatant = Argument(L);
    combatant.life = std::min(combatant.life + Number(L, 2), combatant.max_life);
    return 0;
}

int AddMaxLife(lua_State* L) { Argument(L).max_life += Number(L, 2); return 0; }

// [Letta] 0x001c2670: (bersaglio, quantità, origine), solo OnReceiveDamage del bersaglio.
int SubtractLife(lua_State* L) {
    Combatant& target = Argument(L);
    Combatant& source = Argument(L, 3);
    const int damage = RunHooks(HookKind::ReceiveDamage, Number(L, 2), 0, target, source);
    target.life = std::max(target.life - damage, 0);
    return 0;
}

// [Letta] 0x001be300 e 0x001bc820.
int AddXp(lua_State* L) {
    Combatant& c = Argument(L);
    c.xp = std::min(c.xp + RunHooks(HookKind::ReceiveXp, Number(L, 2), 0, c, c), kCap);
    return 0;
}

int AddGold(lua_State* L) {
    Combatant& c = Argument(L);
    c.gold = std::min(c.gold + RunHooks(HookKind::ReceiveGold, Number(L, 2), 0, c, c), kCap);
    return 0;
}

int SubtractXp(lua_State* L) {
    Combatant& c = Argument(L);
    c.xp = std::max(c.xp - Number(L, 2), 0);
    return 0;
}

// [Letta] 0x001c13c8 e 0x001c0040: stesso dado.
int PercentileChance(lua_State* L) { Push(L, Host(L).sync_dice().Roll(1, 100)); return 1; }
int RandomSync(lua_State* L) {
    const int low = Number(L, 1), high = Number(L, 2);
    Push(L, Host(L).sync_dice().Roll(low, high));
    return 1;
}

// [Letta] 0x001be830. La notifica a OnExtraTurn non è ricostruita.
int ExtraTurn(lua_State* L) { CurrentBattle(L).extra_turn = Number(L, 1) != 0; return 0; }
// [Letta] 0x001846f8: (personaggio, turni).
int MissTurns(lua_State* L) {
    const int character = Number(L, 1);
    CurrentBattle(L).missed_turns[character] = Number(L, 2);
    return 0;
}
int IsGameOver(lua_State* L) { Push(L, CurrentBattle(L).game_over ? 1 : 0); return 1; }

int GetGem(lua_State* L) {
    const auto [x, y] = Cell(L);
    Battle& battle = CurrentBattle(L);
    if (!battle.grid) luaL_error(L, "nessun tabellone");
    Push(L, static_cast<int>(battle.grid->at(x, y)));
    return 1;
}

int SetGem(lua_State* L) {
    const auto [x, y] = Cell(L);
    Battle& battle = CurrentBattle(L);
    if (!battle.grid) luaL_error(L, "nessun tabellone");
    battle.grid->set(x, y, static_cast<Gem>(Number(L, 3)));
    return 0;
}

// [Letta] 0x001a95a8: la gemma è risolta come una linea di una cella per il personaggio di turno.
int DestroyGem(lua_State* L) {
    const auto [x, y] = Cell(L);
    Battle& battle = CurrentBattle(L);
    Combatant* active = nullptr;
    Combatant* enemy = nullptr;
    for (Combatant* combatant : battle.combatants) {
        if (combatant->index == battle.current) active = combatant;
        else if (!enemy) enemy = combatant;
    }
    if (!battle.grid || !battle.grid_dice || !battle.chance_dice || !active || !enemy) {
        luaL_error(L, "battaglia incompleta");
    }
    const Match match = battle.grid->SingleGem(x, y);
    std::vector<Gem> exploded;
    battle.grid->RemoveMatches({match}, *battle.grid_dice, &exploded);
    if (ApplyLineRewards(match.line, *active, *enemy, *battle.chance_dice).extra_turn) battle.extra_turn = true;
    for (const Gem gem : exploded) ApplyExplodedGem(gem, *active, *enemy);
    return 0;
}

// Grafica, suono e testi: nessun effetto sulle regole.
int Ignore(lua_State*) { return 0; }
int Zero(lua_State* L) { Push(L, 0); return 1; }
int EmptyText(lua_State* L) { lua_pushstring(L, ""); return 1; }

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
        Register(state_, this, "GET_MAX_MANA_" + suffix, GetMaxMana, element);
        Register(state_, this, "SET_MANA_" + suffix, SetMana, element);
    }
    const std::pair<const char*, lua_CFunction> functions[] = {
        {"GET_LIFE", GetLife}, {"GET_MAX_LIFE", GetMaxLife}, {"GET_LEVEL", GetLevel}, {"GET_SKILL", GetSkill},
        {"ADD_LIFE", AddLife}, {"ADD_MAX_LIFE", AddMaxLife}, {"SUBTRACT_LIFE", SubtractLife},
        {"ADD_XP", AddXp}, {"SUBTRACT_XP", SubtractXp}, {"ADD_GOLD", AddGold},
        {"PERCENTILE_CHANCE_SYNC", PercentileChance}, {"GET_RANDOM_SYNC", RandomSync},
        {"EXTRA_TURN", ExtraTurn}, {"MISS_TURNS", MissTurns}, {"IS_GAME_OVER", IsGameOver},
        {"GET_GEM", GetGem}, {"SET_GEM", SetGem}, {"DESTROY_GEM", DestroyGem},
        {"NOTIFY_OF_ACTIVATED_ITEM", Ignore}, {"PLAY_SOUND", Ignore}, {"ADD_EFFECT_TO_CHARACTER", Ignore},
        {"ADD_EFFECT_TO_GRID", Ignore}, {"ADD_ANIMEFFECT_TO_CHARACTER", Ignore}, {"ADD_LIGHTNING", Ignore},
        {"ADD_TEXT_MESSAGE2", Ignore}, {"ADD_TEXT_MESSAGE_TO_CHARACTER", Ignore},
        {"GET_CHARACTER_X", Zero}, {"GET_CHARACTER_Y", Zero},
        {"GET_TEXT", EmptyText}, {"GET_TEXT_FORMAT_INT", EmptyText}};
    for (const auto& [name, function] : functions) Register(state_, this, name, function, 0);
}

ScriptHost::~ScriptHost() { lua_close(state_); }

Combatant* ScriptHost::Find(int index) const {
    const auto found = combatants_.find(index);
    if (found != combatants_.end()) return found->second;
    if (battle_) {
        for (Combatant* combatant : battle_->combatants) {
            if (combatant->index == index) return combatant;
        }
    }
    return nullptr;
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
